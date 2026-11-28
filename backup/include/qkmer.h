#ifndef QKMERS_H
#define QKMERS_H

// Define the K-mer data type
typedef struct {
    int32 vl_len_;  // Length of the varlena structure
    char data[FLEXIBLE_ARRAY_MEMBER];  // Flexible array for storing up to 32 chars
} QKmer;

// Function declarations
PG_FUNCTION_INFO_V1(qkmer_in);
Datum qkmer_in(PG_FUNCTION_ARGS);

PG_FUNCTION_INFO_V1(qkmer_out);
Datum qkmer_out(PG_FUNCTION_ARGS);

PG_FUNCTION_INFO_V1(qkmer_length);
Datum qkmer_length(PG_FUNCTION_ARGS);

PG_FUNCTION_INFO_V1(contains);
Datum contains(PG_FUNCTION_ARGS);

#endif /* QKMERS_H */