# `spg_text_inner_consistent()`
```c
spgInnerConsistentIn *in = (spgInnerConsistentIn *) PG_GETARG_POINTER(0);
spgInnerConsistentOut *out = (spgInnerConsistentOut *) PG_GETARG_POINTER(1);

bool collate_is_c = pg_newlocale_from_collation(PG_GET_COLLATION())->collate_is_c;
```
    - `bool collate_is_c` - check if the collation is C. Collation is a set of rules for comparing characters in a language. If the collation is C, it means that the characters are compared byte by byte. If the collation is not C, it means that the characters are compared according to the rules of the language.

## Reconstructing the base value

```c	
// Step 1: Reconstruct the base value
text *reconstrText = reconstruct_base_value(in);
```
This reconstructs the a value that corresponds to how far we have traversed the tree. For example, if we are looking for "cat" and we have traversed the tree to the level where we have read 'c', the `reconstrText` will be "c".

Moreover, this `reconstrText` can also contain a prefix. But it is not clear what this prefix is.

## Initializing the output arrays
```c	
// Step 2: Initialize output arrays
initialize_output_arrays(out, in->nNodes);
```
This initialize_output_arrays is responsible for preparing the output data structures that will store results as the function processes the child nodes of the current tree node.

Imagine you're preparing a list of winners in a competition, but you don't know how many winners there will be upfront. This subfunction sets up three empty lists:
- A list to record the IDs of the winners.
- A list to track the score contributions each winner made.
- A list to save any extra details about the winners (like their profiles). And, importantly, it starts by saying: "Right now, we have zero winners!"

## Processing the child nodes
```c
// Step 3: Process each child node
process_child_nodes(in, out, reconstrText, collate_is_c);
```
The process_child_nodes function iterates through the child nodes of the current node and evaluates whether each child node satisfies specific search criteria. 

To scan all child nodes, reconstruct their values (including the current node's contributions), and determine if they meet the search conditions defined by the query. For nodes that pass, it adds relevant data (like node indices, reconstructed values, and size increments) to the output structure.