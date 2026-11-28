#include "postgres.h"
#include "access/spgist.h"
#include "access/spgist_private.h"

static KMER *reconstruct_base_value(spgInnerConsistentIn *in);
static void initialize_output_arrays(spgInnerConsistentOut *out, int nNodes);
static void process_child_nodes(spgInnerConsistentIn *in, spgInnerConsistentOut *out, KMER *reconstrKmer);
static int process_node_character(int16 nodeChar, KMER *reconstrKmer, int maxReconstrLen);
static bool is_node_consistent(spgInnerConsistentIn *in, KMER *reconstrKmer, int thisLen);
static bool evaluate_strategy(StrategyNumber strategy, int r, int inSize, int thisLen);

Datum
kmer_inner_consistent(PG_FUNCTION_ARGS)
{
    spgInnerConsistentIn *in = (spgInnerConsistentIn *) PG_GETARG_POINTER(0);
    spgInnerConsistentOut *out = (spgInnerConsistentOut *) PG_GETARG_POINTER(1);

    // Step 1: Reconstruct the base value
    KMER *reconstrKmer = reconstruct_base_value(in);

    // Step 2: Initialize output arrays
    initialize_output_arrays(out, in->nNodes);

    // Step 3: Process each child node
    process_child_nodes(in, out, reconstrKmer);

    PG_RETURN_VOID();
}

/* Subfunction to reconstruct the base value */
static KMER *
reconstruct_base_value(spgInnerConsistentIn *in)
{
    KMER *reconstructedValue = (KMER *) DatumGetPointer(in->reconstructedValue);
    KMER *prefixKmer = NULL;
    int prefixSize = 0, maxReconstrLen;

    Assert(reconstructedValue == NULL ? in->level == 0 :
           VARSIZE_ANY_EXHDR(reconstructedValue) == in->level);

    maxReconstrLen = in->level + 1;
    if (in->hasPrefix)
    {
        prefixKmer = (KMER *) DatumGetPointer(in->prefixDatum);
        prefixSize = VARSIZE_ANY_EXHDR(prefixKmer);
        maxReconstrLen += prefixSize;
    }

    KMER *reconstrKmer = (KMER *) palloc(VARHDRSZ + maxReconstrLen);
    SET_VARSIZE(reconstrKmer, VARHDRSZ + maxReconstrLen);

    if (in->level)
        memcpy(reconstrKmer->data, reconstructedValue->data, in->level);
    if (prefixSize)
        memcpy(reconstrKmer->data + in->level, prefixKmer->data, prefixSize);

    return reconstrKmer;
}

/* Subfunction to initialize output arrays */
static void
initialize_output_arrays(spgInnerConsistentOut *out, int nNodes)
{
    out->nodeNumbers = (int *) palloc(sizeof(int) * nNodes);
    out->levelAdds = (int *) palloc(sizeof(int) * nNodes);
    out->reconstructedValues = (Datum *) palloc(sizeof(Datum) * nNodes);
    out->nNodes = 0;
}

/* Subfunction to process child nodes */
static void
process_child_nodes(spgInnerConsistentIn *in, spgInnerConsistentOut *out, KMER *reconstrKmer)
{
    int maxReconstrLen = VARSIZE_ANY_EXHDR(reconstrKmer);
    for (int i = 0; i < in->nNodes; i++)
    {
        int16 nodeChar = DatumGetInt16(in->nodeLabels[i]);
        int thisLen = process_node_character(nodeChar, reconstrKmer, maxReconstrLen);

        if (is_node_consistent(in, reconstrKmer, thisLen))
        {
            out->nodeNumbers[out->nNodes] = i;
            out->levelAdds[out->nNodes] = thisLen - in->level;
            SET_VARSIZE(reconstrKmer, VARHDRSZ + thisLen);
            out->reconstructedValues[out->nNodes] =
                datumCopy(PointerGetDatum(reconstrKmer), false, -1);
            out->nNodes++;
        }
    }
}

/* Subfunction to process the node character */
static int
process_node_character(int16 nodeChar, KMER *reconstrKmer, int maxReconstrLen)
{
    if (nodeChar <= 0)
        return maxReconstrLen - 1;

    ((unsigned char *) VARDATA(reconstrKmer))[maxReconstrLen - 1] = nodeChar;
    return maxReconstrLen;
}

/* Subfunction to check if a node is consistent with the query */
static bool
is_node_consistent(spgInnerConsistentIn *in, KMER *reconstrKmer, int thisLen)
{
    for (int j = 0; j < in->nkeys; j++)
    {
        StrategyNumber strategy = in->scankeys[j].sk_strategy;
        KMER *inKmer = (KMER *) DatumGetPointer(in->scankeys[j].sk_argument);
        int inSize = VARSIZE_ANY_EXHDR(inKmer);

        int r = memcmp(VARDATA(reconstrKmer), VARDATA_ANY(inKmer), Min(inSize, thisLen));

        if (!evaluate_strategy(strategy, r, inSize, thisLen))
            return false;
    }

    return true;
}

/* Subfunction to evaluate the strategy */
static bool
evaluate_strategy(StrategyNumber strategy, int r, int inSize, int thisLen)
{
    switch (strategy)
    {
        case BTLessStrategyNumber:
        case BTLessEqualStrategyNumber:
            return r <= 0;
        case BTEqualStrategyNumber:
            return r == 0 && inSize >= thisLen;
        case BTGreaterEqualStrategyNumber:
        case BTGreaterStrategyNumber:
            return r >= 0;
        case RTPrefixStrategyNumber:
            return r == 0;
        default:
            elog(ERROR, "unrecognized strategy number: %d", strategy);
            return false;
    }
}