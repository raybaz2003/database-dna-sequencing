#include "postgres.h"
#include "fmgr.h"
#include "utils/builtins.h"
#include "utils/lsyscache.h"
#include "utils/pg_locale.h"
#include "utils/rel.h"
#include "utils/spgist.h"
#include "utils/spgist_ltree.h"
#include "utils/typcache.h"

PG_MODULE_MAGIC;

/* SP-GiST inner consistent function */
PG_FUNCTION_INFO_V1(spg_text_inner_consistent);

/* Subfunctions */
static text *reconstruct_base_value(spgInnerConsistentIn *in);
static void initialize_output_arrays(spgInnerConsistentOut *out, int nNodes);
static void process_child_nodes(spgInnerConsistentIn *in, spgInnerConsistentOut *out,
                                text *reconstrText, bool collate_is_c);
static int process_node_character(int16 nodeChar, text *reconstrText, int maxReconstrLen);
static bool is_node_consistent(spgInnerConsistentIn *in, text *reconstrText, int thisLen,
                               bool collate_is_c);
static bool evaluate_strategy(StrategyNumber strategy, int r, int inSize, int thisLen);

/* SP-GiST inner consistent function */

Datum
spg_text_inner_consistent(PG_FUNCTION_ARGS)
{
    spgInnerConsistentIn *in = (spgInnerConsistentIn *) PG_GETARG_POINTER(0);
    spgInnerConsistentOut *out = (spgInnerConsistentOut *) PG_GETARG_POINTER(1);

    bool collate_is_c = pg_newlocale_from_collation(PG_GET_COLLATION())->collate_is_c;

    // Step 1: Reconstruct the base value
    text *reconstrText = reconstruct_base_value(in);

    // Step 2: Initialize output arrays
    initialize_output_arrays(out, in->nNodes);

    // Step 3: Process each child node
    process_child_nodes(in, out, reconstrText, collate_is_c);

    PG_RETURN_VOID();
}

/* Subfunction to reconstruct the base value */
static text *
reconstruct_base_value(spgInnerConsistentIn *in)
{
    text *reconstructedValue = (text *) DatumGetPointer(in->reconstructedValue);
    text *prefixText = NULL;
    int prefixSize = 0, maxReconstrLen; 

    Assert(reconstructedValue == NULL ? in->level == 0 :
           VARSIZE_ANY_EXHDR(reconstructedValue) == in->level);

    maxReconstrLen = in->level + 1;
    if (in->hasPrefix)
    {
        prefixText = DatumGetTextPP(in->prefixDatum);
        prefixSize = VARSIZE_ANY_EXHDR(prefixText);
        maxReconstrLen += prefixSize;
    }

    text *reconstrText = palloc(VARHDRSZ + maxReconstrLen);
    SET_VARSIZE(reconstrText, VARHDRSZ + maxReconstrLen);

    if (in->level)
        memcpy(VARDATA(reconstrText), VARDATA(reconstructedValue), in->level);
    if (prefixSize)
        memcpy(((char *) VARDATA(reconstrText)) + in->level, VARDATA_ANY(prefixText), prefixSize);

    return reconstrText;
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
process_child_nodes(spgInnerConsistentIn *in, spgInnerConsistentOut *out,
                    text *reconstrText, bool collate_is_c)
{
    int maxReconstrLen = VARSIZE_ANY_EXHDR(reconstrText);
    for (int i = 0; i < in->nNodes; i++)
    {
        int16 nodeChar = DatumGetInt16(in->nodeLabels[i]);
        int thisLen = process_node_character(nodeChar, reconstrText, maxReconstrLen);

        if (is_node_consistent(in, reconstrText, thisLen, collate_is_c))
        {
            out->nodeNumbers[out->nNodes] = i;
            out->levelAdds[out->nNodes] = thisLen - in->level;
            SET_VARSIZE(reconstrText, VARHDRSZ + thisLen);
            out->reconstructedValues[out->nNodes] =
                datumCopy(PointerGetDatum(reconstrText), false, -1);
            out->nNodes++;
        }
    }
}

/* Subfunction to process the node character */
static int
process_node_character(int16 nodeChar, text *reconstrText, int maxReconstrLen)
{
    if (nodeChar <= 0)
        return maxReconstrLen - 1;

    ((unsigned char *) VARDATA(reconstrText))[maxReconstrLen - 1] = nodeChar;
    return maxReconstrLen;
}

/* Subfunction to check if a node is consistent with the query */
static bool
is_node_consistent(spgInnerConsistentIn *in, text *reconstrText, int thisLen,
                   bool collate_is_c)
{
    for (int j = 0; j < in->nkeys; j++)
    {
        StrategyNumber strategy = in->scankeys[j].sk_strategy;
        text *inText = DatumGetTextPP(in->scankeys[j].sk_argument);
        int inSize = VARSIZE_ANY_EXHDR(inText);

        // if (SPG_IS_COLLATION_AWARE_STRATEGY(strategy))
        // {
        //     if (collate_is_c)
        //         strategy -= SPG_STRATEGY_ADDITION;
        //     else
        //         continue;
        // }

        int r = memcmp(VARDATA(reconstrText), VARDATA_ANY(inText),
                       Min(inSize, thisLen));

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
