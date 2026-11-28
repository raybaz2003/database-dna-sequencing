#include "postgres.h"
#include "access/spgist_private.h"
#include "access/spgist.h"
#include "access/itup.h"
#include "access/htup_details.h"
#include "catalog/pg_type.h"
#include "utils/builtins.h"
#include "utils/memutils.h"
#include "utils/lsyscache.h"
#include "access/stratnum.h"
#include "utils/elog.h"
#include "common/int.h"
#include "mb/pg_wchar.h"
#include "utils/datum.h"
#include "utils/fmgrprotos.h"
#include "utils/pg_locale.h"
#include "utils/varlena.h"
#include "../utils.h"
#include "spgist_utils.h"

// Function declarations for inner_consistent
static char *reconstruct_base_value(spgInnerConsistentIn *in);
static void initialize_output_arrays(spgInnerConsistentOut *out, int nNodes);
static void process_child_nodes(spgInnerConsistentIn *in, spgInnerConsistentOut *out, char *reconstrKmerStr);
static int process_node_character(int16 nodeChar, char *reconstrKmerStr, int maxReconstrLen);
static bool is_node_consistent(spgInnerConsistentIn *in, char *reconstrKmerStr, int thisLen);
static bool evaluate_strategy(StrategyNumber strategy, int r, int inSize, int thisLen);
static int get_maxReconstrLen(spgInnerConsistentIn *in);


PG_FUNCTION_INFO_V1(kmer_inner_consistent);

Datum
kmer_inner_consistent(PG_FUNCTION_ARGS) {
    spgInnerConsistentIn *in = (spgInnerConsistentIn *) PG_GETARG_POINTER(0);
    spgInnerConsistentOut *out = (spgInnerConsistentOut *) PG_GETARG_POINTER(1);

    // Step 1: Reconstruct the base value
    char *reconstrKmerStr = reconstruct_base_value(in);

    // Step 2: Initialize output arrays
    initialize_output_arrays(out, in->nNodes);

    // Step 3: Process each child node
    process_child_nodes(in, out, reconstrKmerStr);

    PG_RETURN_VOID();
}


static int get_maxReconstrLen(spgInnerConsistentIn *in) {
    /*
    * The maximum length of the reconstructed k-mer is the level of the inner tuple
    * plus 1 (for the new character). If a prefix is present, the maximum length
    * is increased by the size of the prefix.
    */
    int maxReconstrLen = in->level + 1;
    int prefixSize = 0;

    if (in->hasPrefix) {
        KMER *prefixKmer = (KMER *) DatumGetPointer(in->prefixDatum);
        prefixSize = prefixKmer->vl_nucleotide_count;
        maxReconstrLen += prefixSize;
    }

    return maxReconstrLen;
}

/* Subfunction to reconstruct the base value */
static char * reconstruct_base_value(spgInnerConsistentIn *in) {
    KMER *reconstructedValue = (KMER *) DatumGetPointer(in->reconstructedValue);
    char *prefixStr;
    char *reconstructedValueStr;
    char *reconstrKmerStr;
    int prefixSize = 0, maxReconstrLen;

    if (reconstructedValue == NULL) {
        reconstructedValueStr = NULL;
    } else {
        reconstructedValueStr = data_to_str(reconstructedValue, "KMER");
    }

    // If the reconstructed value is NULL, the level must be 0
    Assert(reconstructedValue == NULL ? in->level == 0 :
           reconstructedValue->vl_nucleotide_count == in->level);

    // Calculate the maximum length of the reconstructed k-mer
    maxReconstrLen = get_maxReconstrLen(in);

    // Allocate memory for reconstructed k-mer Str
    reconstrKmerStr = palloc(maxReconstrLen);
    // Copy the reconstructed value and prefix into the new k-mer
    if (in->level) {
        memcpy(reconstrKmerStr, reconstructedValueStr, in->level);
    }
    if (prefixSize) {
        memcpy(reconstrKmerStr + in->level, prefixStr, prefixSize);
    }

    return reconstrKmerStr;
}

/* Subfunction to initialize output arrays */
static void
initialize_output_arrays(spgInnerConsistentOut *out, int nNodes) {
    out->nodeNumbers = (int *) palloc(sizeof(int) * nNodes);
    out->levelAdds = (int *) palloc(sizeof(int) * nNodes);
    out->reconstructedValues = (Datum *) palloc(sizeof(Datum) * nNodes);
    out->nNodes = 0;
}

/* Subfunction to process child nodes */
static void process_child_nodes(spgInnerConsistentIn *in, spgInnerConsistentOut *out, char *reconstrKmerStr) {
    int maxReconstrLen = get_maxReconstrLen(in);

    // For each child node, process the node character and check consistency
    for (int i = 0; i < in->nNodes; i++) {
        int16 nodeChar = DatumGetInt16(in->nodeLabels[i]);

        // Add the new character to the reconstructed k-mer and get the new length
        int thisLen = process_node_character(nodeChar, reconstrKmerStr, maxReconstrLen);
        /* elog(INFO, "reconstrKmerStr: %s, thisLen: %d, maxReconstrLen: %d", reconstrKmerStr, thisLen, maxReconstrLen); */
        KMER *reconstrKmerNew = (KMER *) allocate_and_copy_binary(reconstrKmerStr, thisLen);

        // If the node is consistent with the query, add it to the output arrays
        if (is_node_consistent(in, reconstrKmerStr, thisLen)) {
            /* elog(INFO, "char %c is consistent", (unsigned char) nodeChar); */
            out->nodeNumbers[out->nNodes] = i;
            out->levelAdds[out->nNodes] = thisLen - in->level;
            out->reconstructedValues[out->nNodes] =
                    datumCopy(PointerGetDatum(reconstrKmerNew), false, -1);
            out->nNodes++;
        }
    }
}

/*
 * Subfunction to process the node character. If the node character is negative,
    * we have reached a leaf node and do not need to add a new character. Otherwise,
    * we add the new character to the reconstructed k-mer.
*/
static int process_node_character(int16 nodeChar, char *reconstrKmerStr, int maxReconstrLen) {
    // If nodechar is negative, we reached a leaf node --> No need to add a new character
    if (nodeChar <= 0) return maxReconstrLen - 1;

    // Add the new character to the reconstructed k-mer
    reconstrKmerStr[maxReconstrLen - 1] = (unsigned char) nodeChar;
    return maxReconstrLen;
}

/* Subfunction to check if a node is consistent with the query */
static bool is_node_consistent(spgInnerConsistentIn *in, char *reconstrKmerStr, int thisLen) {
    // If the node is consistent, it must satisfy all the scan keys
    for (int j = 0; j < in->nkeys; j++) {
        StrategyNumber strategy = in->scankeys[j].sk_strategy;
        KMER *inKmer = (KMER *) DatumGetPointer(in->scankeys[j].sk_argument);
        char *inKmerStr = data_to_str(inKmer, "KMER");
        int inSize = inKmer->vl_nucleotide_count;

        // Check if the node (reconstructed k-mer) with the added char satisfies the argument of the scan key
        int r = memcmp(reconstrKmerStr, inKmerStr, Min(inSize, thisLen));

        // If the node is not consistent, return false
        if (!evaluate_strategy(strategy, r, inSize, thisLen))
            return false;
    }

    return true;
}

/* Subfunction to evaluate the strategy */
static bool evaluate_strategy(StrategyNumber strategy, int r, int inSize, int thisLen) {
    switch (strategy) {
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