#ifndef DNA_H
#define DNA_H

/* Structure to represent DNA sequences */
typedef struct {
    int32 vl_len_;  // Length of the varlena structure
    char data[FLEXIBLE_ARRAY_MEMBER];  // Flexible array for storing the sequence
} DNA;

// Function declarations
PG_FUNCTION_INFO_V1(dna_in);
Datum dna_in(PG_FUNCTION_ARGS);

PG_FUNCTION_INFO_V1(dna_out);
Datum dna_out(PG_FUNCTION_ARGS);

PG_FUNCTION_INFO_V1(dna_recv);
Datum dna_recv(PG_FUNCTION_ARGS);

PG_FUNCTION_INFO_V1(dna_send);
Datum dna_send(PG_FUNCTION_ARGS);

PG_FUNCTION_INFO_V1(dna_length);
Datum dna_length(PG_FUNCTION_ARGS);

#endif /* DNA_H */