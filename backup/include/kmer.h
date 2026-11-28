#ifndef KMERS_H
#define KMERS_H

// Define the K-mer data type
typedef struct {
    int32 vl_len_;  // Length of the varlena structure
    char data[FLEXIBLE_ARRAY_MEMBER];  // Keyword in C, Flexible array for storing up to 32 chars
} Kmer;

// Function declarations
PG_FUNCTION_INFO_V1(kmer_in);
Datum kmer_in(PG_FUNCTION_ARGS);

PG_FUNCTION_INFO_V1(kmer_out);
Datum kmer_out(PG_FUNCTION_ARGS);

PG_FUNCTION_INFO_V1(kmer_length);
Datum kmer_length(PG_FUNCTION_ARGS);

PG_FUNCTION_INFO_V1(generate_kmers);
Datum generate_kmers(PG_FUNCTION_ARGS);

PG_FUNCTION_INFO_V1(kmer_eq);
Datum kmer_eq(PG_FUNCTION_ARGS);

PG_FUNCTION_INFO_V1(starts_with);
Datum starts_with(PG_FUNCTION_ARGS);

#endif /* KMERS_H */