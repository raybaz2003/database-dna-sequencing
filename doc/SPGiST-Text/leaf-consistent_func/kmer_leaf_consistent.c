# include "postgres.h"
# include "access/spgist.h"
# include "access/spgist_private.h"

typedef struct {
    int32 vl_len_;  // Length of the varlena structure
    char data[FLEXIBLE_ARRAY_MEMBER];  // Flexible array for storing up to 32 chars
} KMER;

bool perform_comparisons(spgLeafConsistentIn *in, KMER *fullValue, spgLeafConsistentOut *out);
bool check_prefix_strategy(KMER *query, int queryLen, KMER *fullValue, spgLeafConsistentOut *out);

Datum
kmer_leaf_consistent(PG_FUNCTION_ARGS) {
    spgLeafConsistentIn *in = (spgLeafConsistentIn *) PG_GETARG_POINTER(0);
    spgLeafConsistentOut *out = (spgLeafConsistentOut *) PG_GETARG_POINTER(1);
    bool res;

    out->recheck = false; // PostgreSQL trusts the index result without verifying it further
    // 1. Reconstruct the full value
    KMER *fullValue = reconstruct_full_value(in, out);
    char *fullValueStr = fullValue->data;
    // 2. Perform the required comparisons
    res = perform_comparisons(in, fullValue, out);
    PG_RETURN_BOOL(res);
}

KMER *get_reconstructed_value(spgLeafConsistentIn *in) {
    if (DatumGetPointer(in->reconstructedValue)) {
        return (KMER *) DatumGetPointer(in->reconstructedValue);
    }
    return NULL;
}

int calculate_full_length(int level, KMER *leafValue) {
    return level + VARSIZE_ANY_EXHDR(leafValue);
}

static char *handle_empty_leaf_value(KMER *reconstrValue, spgLeafConsistentOut *out) {
    char *fullValue = reconstrValue->data;
    out->leafValue = PointerGetDatum(reconstrValue);
    return fullValue;
}

static char *handle_non_empty_leaf_value(int level, KMER *reconstrValue, KMER *leafValue, spgLeafConsistentOut *out, int fullLen) {
    char *fullValue = (char *) palloc(fullLen + 1);
    if (level) {
        memcpy(fullValue, reconstrValue->data, level);
    }
    if (VARSIZE_ANY_EXHDR(leafValue) > 0) {
        memcpy(fullValue + level, leafValue->data, VARSIZE_ANY_EXHDR(leafValue));
    }
    KMER *out_leafValue = (KMER *) allocate_and_copy(fullValue, fullLen);
    out->leafValue = PointerGetDatum(out_leafValue);
    return fullValue;
}

static KMER* reconstruct_full_value(spgLeafConsistentIn *in, spgLeafConsistentOut *out) {
    int level = in->level;
    KMER *leafValue = (KMER *) DatumGetPointer(in->leafDatum);
    KMER *reconstrValue = get_reconstructed_value(in);
    int fullLen = calculate_full_length(level, leafValue);
    char *fullValue_char;

    Assert(reconstrValue == NULL ? level == 0 : VARSIZE_ANY_EXHDR(reconstrValue) == level);

    if (VARSIZE_ANY_EXHDR(leafValue) == 0 && level > 0) {
        fullValue_char = handle_empty_leaf_value(reconstrValue, out);
    } else {
        fullValue_char = handle_non_empty_leaf_value(level, reconstrValue, leafValue, out, fullLen);
    }
    KMER *fullValue = (KMER *) allocate_and_copy(fullValue_char, fullLen);
    char* fullValueStr = fullValue->data;
    return fullValue;
} 

static bool perform_comparisons(spgLeafConsistentIn *in, KMER *fullValue, spgLeafConsistentOut *out) {
    bool res = true;
    for (int j = 0; j < in->nkeys; j++) {
        StrategyNumber strategy = in->scankeys[j].sk_strategy;
        KMER *query = (KMER *) DatumGetPointer(in->scankeys[j].sk_argument);
        int queryLen = VARSIZE_ANY_EXHDR(query);
        int r;
        switch (strategy) {
            case 20: // Prefix search
                res = check_prefix_strategy(query, queryLen, fullValue, out);
                if (!res) break;
                continue;

            case 3: // Equality
                res = (VARSIZE_ANY_EXHDR(fullValue) == queryLen) &&
                  memcmp(fullValue->data, query->data, queryLen) == 0;
                if (!res) break;
                continue;

            case 4: // Potential wildcard/pattern match
                res = (VARSIZE_ANY_EXHDR(fullValue) >= queryLen) &&
                  memcmp(fullValue->data, query->data, queryLen) == 0;
                if (!res) break;
                continue;

            default:
                continue;
        }

        if (!res) break; /* no need to consider remaining conditions */
    }
    return res;
}

static bool check_prefix_strategy(KMER *query, int queryLen, KMER *fullValue, spgLeafConsistentOut *out) {
    return (VARSIZE_ANY_EXHDR(fullValue) >= queryLen) &&
           memcmp(fullValue->data, query->data, queryLen) == 0;
}