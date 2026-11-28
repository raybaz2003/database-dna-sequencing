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

// Function declarations for leaf_consistent
KMER *get_reconstructed_value(spgLeafConsistentIn *in);

int calculate_full_length(int level, KMER *leafValue);
static char *handle_empty_leaf_value(KMER *reconstrValue, spgLeafConsistentOut *out);
static char * handle_non_empty_leaf_value(int level, KMER *reconstrValue, KMER *leafValue, spgLeafConsistentOut *out, int fullLen);
static KMER *reconstruct_full_value(spgLeafConsistentIn *in, spgLeafConsistentOut *out);
static bool perform_comparisons(spgLeafConsistentIn *in, KMER *fullValue, spgLeafConsistentOut *out);
static bool check_prefix_strategy(KMER *query, int queryLen, KMER *fullValue, spgLeafConsistentOut *out);


/*
 * This function checks if a leaf tuple in the SP-GiST index is consistent with the query.
 */
PG_FUNCTION_INFO_V1(kmer_leaf_consistent);
Datum
kmer_leaf_consistent(PG_FUNCTION_ARGS) {
    spgLeafConsistentIn *in = (spgLeafConsistentIn *) PG_GETARG_POINTER(0);
    spgLeafConsistentOut *out = (spgLeafConsistentOut *) PG_GETARG_POINTER(1);
    bool res;
    KMER *fullValue;

    out->recheck = false; // PostgreSQL trusts the index result without verifying it further
    // 1. Reconstruct the full value
    fullValue = reconstruct_full_value(in, out);

    // 2. Perform the required comparisons
    res = perform_comparisons(in, fullValue, out);
    PG_RETURN_BOOL(res);
}

/*
 * Handles the case where the leaf value is empty and returns the reconstructed value as a string.
 */
static char* handle_empty_leaf_value(KMER *reconstrValue, spgLeafConsistentOut *out) {
    char* fullValue = data_to_str(reconstrValue, "KMER");
    out->leafValue = PointerGetDatum(reconstrValue);
    return fullValue;
}

/*
 * Handles the case where the leaf value is not empty, reconstructs the full value, and returns it as a string.
 */
static char* handle_non_empty_leaf_value(int level, KMER *reconstrValue, KMER *leafValue, spgLeafConsistentOut *out, int fullLen) {
    char* fullValue = palloc(fullLen);
    KMER *out_leafValue;

    // Copy the reconstructed part of the k-mer sequence
    if (level > 0) {
        memcpy(fullValue, data_to_str(reconstrValue, "KMER"), level);
    }

    // Copy the data from the current leaf node (nucleotide count determines how much to copy)
    if (leafValue->vl_nucleotide_count > 0) {
        memcpy(fullValue + level, data_to_str(leafValue, "KMER"), leafValue->vl_nucleotide_count);
    }

    // Allocate a new KMER structure for the output leaf value and copy the binary data
    out_leafValue = (KMER *) allocate_and_copy_binary(fullValue, fullLen);
    out->leafValue = PointerGetDatum(out_leafValue);

    return fullValue;  // Return the full reconstructed value
}

/*
 * Reconstructs the full value of the k-mer sequence from the input and output structures.
 */
static KMER *reconstruct_full_value(spgLeafConsistentIn *in, spgLeafConsistentOut *out) {
    KMER *fullValue;
    char* fullValue_char;
    int fullLen;
    KMER *leafValue;
    KMER *reconstrValue;

    int level = in->level;
    reconstrValue = get_reconstructed_value(in);
    leafValue = (KMER *) DatumGetPointer(in->leafDatum);
    fullLen = calculate_full_length(level, leafValue);

    Assert(reconstrValue == NULL ? level == 0 : reconstrValue->vl_nucleotide_count == level);

    if (leafValue->vl_nucleotide_count == 0 && level > 0) {
        fullValue_char = handle_empty_leaf_value(reconstrValue, out);
    } else {
        fullValue_char = handle_non_empty_leaf_value(level, reconstrValue, leafValue, out, fullLen);
    }

    fullValue = (KMER *) allocate_and_copy_binary(fullValue_char, fullLen);

    return fullValue;
}

/*
 * Performs the required comparisons between the query and the full value.
 */
static bool perform_comparisons(spgLeafConsistentIn *in, KMER *fullValue, spgLeafConsistentOut *out) {
    char *fullValueStr = data_to_str(fullValue, "KMER");
    int fullValueLen = fullValue->vl_nucleotide_count;

    // Perform the required comparisons
    for (int j = 0; j < in->nkeys; j++) {
        StrategyNumber strategy = in->scankeys[j].sk_strategy;
        KMER *query = (KMER *) DatumGetPointer(in->scankeys[j].sk_argument);
        char *queryStr = data_to_str(query, "KMER");
        int queryLen = query->vl_nucleotide_count;

        // Compare the query with the full value
        int cmp = memcmp(fullValueStr, queryStr, Min(fullValueLen, queryLen));

        switch (strategy) {
            case RTPrefixStrategyNumber: // Prefix search = 28
                if (!check_prefix_strategy(query, query->vl_nucleotide_count, fullValue, out)) return false;
                break;

            case BTEqualStrategyNumber: // Equality
                if (fullValueLen != queryLen || cmp != 0) return false;
                break;

            case BTLessStrategyNumber: // Less than
                if (cmp >= 0) return false;
                break;

            case BTLessEqualStrategyNumber: // Less than or equal
                if (cmp > 0) return false;
                break;

            case BTGreaterStrategyNumber: // Greater than
                if (cmp <= 0) return false;
                break;

            case BTGreaterEqualStrategyNumber: // Greater than or equal
                if (cmp < 0) return false;
                break;

            default:
                elog(ERROR, "unrecognized strategy number: %d", strategy);
                return false;
        }
    }
    return true;
}

/*
 * Checks if the query is a prefix of the full value.
 */
static bool check_prefix_strategy(KMER *query, int queryLen, KMER *fullValue, spgLeafConsistentOut *out) {
    char *fullValueStr = data_to_str(fullValue, "KMER");
    char *queryStr = data_to_str(query, "KMER");
    return (fullValue->vl_nucleotide_count >= queryLen) &&
           memcmp(fullValueStr, queryStr, queryLen) == 0;
}

/*
 * Retrieves the reconstructed value from the input structure.
 */
KMER *get_reconstructed_value(spgLeafConsistentIn *in) {
    if (DatumGetPointer(in->reconstructedValue)) {
        return (KMER *) DatumGetPointer(in->reconstructedValue);
    }
    return NULL;
}

/*
 * Calculates the full length of the k-mer sequence at a certain level.
 */
int calculate_full_length(int level, KMER *leafValue) {
    return level + leafValue->vl_nucleotide_count;
}