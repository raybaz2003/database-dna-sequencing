## Bit encoding
Encode each nucleotide as 2 bits:
- A = 00, T = 11, C = 01, G = 10
- 4 nucleotides in 1 byte (uint8_t)
```c
char* seq = "ATCG";
uint8_t encoded = 0;
for (int i = 0; i < 4; i++) {
    encoded = (encoded << 2) | (seq[i] >> 1);
}
```
- commpare DNA sequence: `memcmp(seq1, seq2, len/4) == 0`

## Hashing for comparisons
Comparison using strcmp is slow.
```c
char* seq1 = "ATCG";
char* seq2 = "ATCG";
if (strcmp(seq1, seq2) == 0) {
    // equal
}
```
Instead we can hash the sequences when they are first inserted into the database.

To speed up comparisons, we can first compare the hash values of the sequences (which is much faster than comparing the sequences themselves). 
- If the hash values are different, the sequences are different.
- If the hash values are the same, we can then compare the sequences themselves.

Here is a simple pseudo-code example:
```c
char* seq1 = "ATCG";
char* seq2 = "ATCG";
uint32_t hash1 = hash(seq1);
uint32_t hash2 = hash(seq2);
if (hash1 == hash2) {
    if (strcmp(seq1, seq2) == 0) {
        // equal
    }
} else {
    // different
}
```

## Suffix trees or Arrays for searching and comparing
<u>ChatGPT</u> :
- If you need to frequently compare long sequences or search for subsequences within the DNA type, consider using suffix trees or suffix arrays. These data structures can allow for efficient pattern matching and comparison.

- However, they can be complex to implement as a custom data type in PostgreSQL and may only be worth it if you’re doing extensive substring searching.
