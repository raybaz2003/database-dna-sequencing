# include "postgres.h"
# include "access/spgist.h"
# include "access/spgist_private.h"

Datum spg_text_leaf_consistent(PG_FUNCTION_ARGS)
{
    spgLeafConsistentIn *in = (spgLeafConsistentIn *) PG_GETARG_POINTER(0);
    spgLeafConsistentOut *out = (spgLeafConsistentOut *) PG_GETARG_POINTER(1);
    bool res;

    /* Initialize the result as true */
    out->recheck = false;

    /* Reconstruct the full string represented by this leaf tuple */
    text *fullValue = reconstruct_full_value(in, out);

    /* Perform the required comparisons */
    res = perform_comparisons(in, fullValue, out);

    PG_RETURN_BOOL(res);
}

/* Function to retrieve the reconstructed value */
static text *get_reconstructed_value(spgLeafConsistentIn *in)
{
    if (DatumGetPointer(in->reconstructedValue))
        return (text *) DatumGetPointer(in->reconstructedValue);
    return NULL;
}

/* Function to calculate the full length of the reconstructed value */
static int calculate_full_length(int level, text *leafValue)
{
    return level + VARSIZE_ANY_EXHDR(leafValue);
}

/* Function to handle the case where the leaf value is empty */
static char *handle_empty_leaf_value(text *reconstrValue, spgLeafConsistentOut *out)
{
    char *fullValue = VARDATA(reconstrValue);
    out->leafValue = PointerGetDatum(reconstrValue);
    return fullValue;
}

/* Function to handle the case where the leaf value is not empty */
static char *handle_non_empty_leaf_value(int level, text *reconstrValue, text *leafValue, spgLeafConsistentOut *out, int fullLen)
{
    text *fullText = palloc(VARHDRSZ + fullLen);
    SET_VARSIZE(fullText, VARHDRSZ + fullLen);
    char *fullValue = VARDATA(fullText);

    if (level)
        memcpy(fullValue, VARDATA(reconstrValue), level);

    if (VARSIZE_ANY_EXHDR(leafValue) > 0)
        memcpy(fullValue + level, VARDATA_ANY(leafValue), VARSIZE_ANY_EXHDR(leafValue));

    out->leafValue = PointerGetDatum(fullText);
    return fullValue;
}

/* Function to reconstruct the full string represented by the leaf tuple */
static text *reconstruct_full_value(spgLeafConsistentIn *in, spgLeafConsistentOut *out)
{
    int level = in->level;
    text *leafValue = DatumGetTextPP(in->leafDatum);
    text *reconstrValue = get_reconstructed_value(in);
    int fullLen = calculate_full_length(level, leafValue);
    char *fullValue;

    Assert(reconstrValue == NULL ? level == 0 : VARSIZE_ANY_EXHDR(reconstrValue) == level);

    if (VARSIZE_ANY_EXHDR(leafValue) == 0 && level > 0)
    {
        fullValue = handle_empty_leaf_value(reconstrValue, out);
    }
    else
    {
        fullValue = handle_non_empty_leaf_value(level, reconstrValue, leafValue, out, fullLen);
    }

    return fullValue;
}

/* Function to perform the required comparisons */
static bool perform_comparisons(spgLeafConsistentIn *in, text *fullValue, spgLeafConsistentOut *out)
{
    bool res = true;

    for (int j = 0; j < in->nkeys; j++)
    {
        StrategyNumber strategy = in->scankeys[j].sk_strategy;
        text *query = DatumGetTextPP(in->scankeys[j].sk_argument);
        int queryLen = VARSIZE_ANY_EXHDR(query);
        int r;

        if (strategy == RTPrefixStrategyNumber)
        {
            res = check_prefix_strategy(query, queryLen, fullValue, out);
            if (!res)
                break;
            continue;
        }

        if (SPG_IS_COLLATION_AWARE_STRATEGY(strategy))
        {
            r = collation_aware_comparison(fullValue, query, queryLen);
        }
        else
        {
            r = non_collation_aware_comparison(fullValue, query, queryLen);
        }

        res = apply_comparison_strategy(strategy, r);

        if (!res)
            break; /* no need to consider remaining conditions */
    }

    return res;
}

/* Helper function for prefix strategy comparison */
static bool check_prefix_strategy(text *query, int queryLen, text *fullValue, spgLeafConsistentOut *out)
{
    return (VARSIZE_ANY_EXHDR(fullValue) >= queryLen) ||
           DatumGetBool(DirectFunctionCall2Coll(text_starts_with,
                                                PG_GET_COLLATION(),
                                                out->leafValue,
                                                PointerGetDatum(query)));
}

/* Helper function for collation-aware comparison */
static int collation_aware_comparison(text *fullValue, text *query, int queryLen)
{
    int fullLen = VARSIZE_ANY_EXHDR(fullValue);
    Assert(pg_verifymbstr(fullValue, fullLen, false));

    return varstr_cmp(VARDATA(fullValue), fullLen,
                      VARDATA_ANY(query), queryLen,
                      PG_GET_COLLATION());
}

/* Helper function for non-collation-aware comparison */
static int non_collation_aware_comparison(text *fullValue, text *query, int queryLen)
{
    int fullLen = VARSIZE_ANY_EXHDR(fullValue);
    int r = memcmp(VARDATA(fullValue), VARDATA_ANY(query), Min(queryLen, fullLen));

    if (r == 0)
    {
        if (queryLen > fullLen)
            r = -1;
        else if (queryLen < fullLen)
            r = 1;
    }

    return r;
}

/* Helper function to apply comparison strategy */
static bool apply_comparison_strategy(StrategyNumber strategy, int r)
{
    bool res = false;

    switch (strategy)
    {
        case BTLessStrategyNumber:
            res = (r < 0);
            break;
        case BTLessEqualStrategyNumber:
            res = (r <= 0);
            break;
        case BTEqualStrategyNumber:
            res = (r == 0);
            break;
        case BTGreaterEqualStrategyNumber:
            res = (r >= 0);
            break;
        case BTGreaterStrategyNumber:
            res = (r > 0);
            break;
        default:
            elog(ERROR, "unrecognized strategy number: %d", strategy);
            res = false;
            break;
    }

    return res;
}
