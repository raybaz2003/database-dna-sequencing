# `spg_text_leaf_consistent()`
Determines if a leaf tuple (text value) matches the search criteria (scan keys).

## Role of leaf_consistent()
   - `leaf_consistent()` does not traverse the tree or select child nodes. Instead, it evaluates whether a specific leaf tuple satisfies the query conditions.

   - It operates only after SP-GiST has narrowed down potential candidates to a particular leaf node (or a few leaves) based on the query criteria.
    
   - **Key role**: Verifies exact matches or conditions for the query at the leaf level. For example:
        - Does the text in the leaf node match the search key?
        - Does the text satisfy a prefix condition, inequality, etc.?

## Summary
### Intuitive Summary of `spg_text_leaf_consistent()`

This function checks if a "leaf" value in a text index matches certain search criteria:

1. **Prepare Inputs**  
   - Take the input (search keys and current value) and set up the output.

2. **Rebuild the Full Text**  
   - Combine the already-processed part (`reconstructed value`) with the current chunk (`leaf value`) to recreate the full string being checked.

3. **Check Conditions for Each Search Key**  
   - For each search key (e.g., looking for text equality, prefix match, etc.):
     - **Prefix Check**: If the search strategy is "prefix match," confirm the full text starts with the query. Stop early if it doesn’t match.
     - **Other Comparisons**:  
       - Compare the full text to the query based on the strategy (e.g., "equals," "less than").  
       - Adjust for collation (locale-specific sorting) if needed.

4. **Return the Result**  
   - If all conditions are satisfied, return `true`; otherwise, return `false`.  

The function efficiently reconstructs text and checks specific matching rules, breaking out early when mismatches occur.

## Initializing the function
```c
spgLeafConsistentIn *in = (spgLeafConsistentIn *) PG_GETARG_POINTER(0);
spgLeafConsistentOut *out = (spgLeafConsistentOut *) PG_GETARG_POINTER(1);
bool res;
```
   - `spgLeafConsistentIn *in` - input data for the function.
   - `spgLeafConsistentOut *out` - output data for the function.

## Reconstruction of the full value
```c
/* Reconstruct the full string represented by this leaf tuple */
   text *fullValue = reconstruct_full_value(in, out);
```
What does this reconstruction do?

Basically, it does :

`reconstructed value` + `leaf value` = `full value`.

   - `text *fullValue` - reconstructed full value.
   - `text *reconstructed value` - part of the word that we already read.
   - `text *leaf value` - If it is empty, we set the `leaf value` to the `reconstructed value`. --> why?
<!--
### `reconstruct_full_value(in, out)`
```c
text *leafValue = DatumGetTextPP(in->leafDatum);
text *reconstrValue = get_reconstructed_value(in);
```
   - `text *fullValue` - reconstructed full value.
   - `text *leafValue` - `in->leafDatum` (ex: "at" if we are looking for "cat" if we already read 'c').
   - `text *reconstrValue` - `in->reconstructedValue` (ex: "c" if we are looking for "cat" if we already read 'c').

We see that the input contains a reconstructed value (`in->reconstructedValue`). This a the part of the word that we already read. For example, if we are looking for "cat" and we already read 'c', `in->reconstructedValue` will be "c".
   - <u>Note</u>: `in->reconstructedValue` can be `NULL`.

```c
/* Function to calculate the full length of the reconstructed value */
static int calculate_full_length(int level, text *leafValue)
{
    return level + VARSIZE_ANY_EXHDR(leafValue);
}
```

```c
int fullLen = calculate_full_length(level, leafValue);
```
   - `int fullLen` - full length of the reconstructed value. It is the whole word. Imagine we are looking for "cat", we are at level 2. We read 'c' and the leafValue is "at". The full length is 3.

```c
int fullLen = calculate_full_length(level, leafValue);
char *fullValue;

Assert(reconstrValue == NULL ? level == 0 : VARSIZE_ANY_EXHDR(reconstrValue) == level);
```
Here we just check if the level is 0 if `reconstrValue` is `NULL`. Otherwise, we check if the level is equal to the size of `reconstrValue` (since `reconstrValue` is the part of the word that we already read).

```c
if (VARSIZE_ANY_EXHDR(leafValue) == 0 && level > 0) {
   fullValue = handle_empty_leaf_value(reconstrValue, out);
} else {
   fullValue = handle_non_empty_leaf_value(level, reconstrValue, leafValue, out, fullLen);
}
```

### `handle_empty_leaf_value(reconstrValue, out)`

```c	
/* Function to handle the case where the leaf value is empty */
static char *handle_empty_leaf_value(text *reconstrValue, spgLeafConsistentOut *out)
{
    char *fullValue = VARDATA(reconstrValue);
    out->leafValue = PointerGetDatum(reconstrValue);
    return fullValue;
}
```

So if the leaf value is empty, the full reconstructed value is the reconstructed value itself.

### `handle_non_empty_leaf_value(level, reconstrValue, leafValue, out, fullLen)`

```c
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
```

If the leaf value is not empty, we allocate memory for the full reconstructed value and copy the reconstructed value and the leaf value into it. 

So the full reconstructed value = reconstructed value + leaf value.
-->

## Comparison
```c
/* Perform the required comparisons */
res = perform_comparisons(in, fullValue, out);
```

```c
bool res = true;

for (int j = 0; j < in->nkeys; j++)
{...}
```
We will assume we have only one key for now. This corresponds to the case where, for example, we are looking for a word like "cat".
   
```c
StrategyNumber strategy = in->scankeys[j].sk_strategy;
text *query = DatumGetTextPP(in->scankeys[j].sk_argument);
int queryLen = VARSIZE_ANY_EXHDR(query);
int r;
```
   - `StrategyNumber strategy` - Could be "=", "<" , ">" , etc. This determines the type of comparison we will do between the search key and the fullValue.
   - `text *query` - search key.
   - `int queryLen` - length of the search key.
   - `int r` - result of the comparison.

```c
if (strategy == RTPrefixStrategyNumber) {
   res = check_prefix_strategy(query, queryLen, fullValue, out);
   if (!res) break;
   continue;
}
```
It checks if the strategy is a prefix strategy. If it is, it calls the `check_prefix_strategy()` function.

The `check_prefix_strategy()` function checks if the fullValue is a prefix of the search key.

```c
if (SPG_IS_COLLATION_AWARE_STRATEGY(strategy)) {
   r = collation_aware_comparison(fullValue, query, queryLen);
} else {
   r = non_collation_aware_comparison(fullValue, query, queryLen);
}
```
If the strategy is collation-aware, it calls the `collation_aware_comparison()`. This function compares the fullValue and the search key using the collation rules.

If 
   - r < 0 : fullValue < query
   - r = 0 : fullValue = query
   - r > 0 : fullValue > query

```c
res = apply_comparison_strategy(strategy, r);
```
It applies the comparison strategy to the result of the comparison.
If the strategy is "=", it returns true if r = 0.

## Returning the result
We go back where we left off.
```c
/* Perform the required comparisons */
res = perform_comparisons(in, fullValue, out);
PG_RETURN_BOOL(res);
```
So if the comparison between the search key and the fullValue is true, we return true.