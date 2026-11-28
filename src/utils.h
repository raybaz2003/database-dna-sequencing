#ifndef UTILS_H
#define UTILS_H

/**
 * The DNA, KMER, and QKMER structures are used to store nucleotide sequences in a compact encoded format.
 * Each structure contains:
 * - vl_len_: The length of the entire varlena structure, which includes both the header and the data.
 * - data: A flexible array member for storing the encoded sequence.
 *
 * The vl_len_ value is calculated differently for each type as follows:
 *
 * DNA and KMER Types:
 * - Each nucleotide is encoded using 2 bits.
 * - vl_len_ = 4 + ((length + 3) / 4), where 4 bytes represent the size of vl_len_ itself and ((length + 3) / 4) represents
 *   the number of bytes needed to store the encoded sequence (rounded up if the length is not a multiple of 4).
 *
 * QKMER Type:
 * - Each nucleotide is encoded using 4 bits to accommodate ambiguous characters.
 * - vl_len_ = 4 + ((length + 1) / 2), where 4 bytes represent the size of vl_len_ itself and ((length + 1) / 2) represents
 *   the number of bytes needed to store the encoded sequence (rounded up if the length is not a multiple of 2).
 */
typedef struct {
    int32 vl_len_;  // Length of the varlena structure (in bytes)
    uint16_t vl_nucleotide_count;
    uint8_t data[FLEXIBLE_ARRAY_MEMBER];  // Flexible array for storing the encoded sequence
} DNA;
typedef struct {
    int32 vl_len_;  // Length of the varlena structure (in bytes)
    uint16_t vl_nucleotide_count;
    uint8_t data[FLEXIBLE_ARRAY_MEMBER];  // Flexible array for storing the encoded sequence
} KMER;
typedef struct {
    int32 vl_len_;  // Length of the varlena structure (in bytes)
    uint16_t vl_nucleotide_count;
    uint8_t data[FLEXIBLE_ARRAY_MEMBER];  // Flexible array for storing the encoded sequence
} QKMER;


// Longest k-mer / qkmer: 32 nucleotides fit in 64 bits with the 2-bit encoding
#define MAX_KMER_LENGTH 32

// Returns a palloc'd upper-case copy of str (input is case-insensitive)
char *uppercase_copy(const char *str);

// Function to validate DNA sequences
void validate_dna_sequence(const char *sequence);
void validate_qkmer_sequence(const char *sequence);

// Functions to allocate memory and copy data
uint8_t encode_nucleotide(char nucleotide);
uint8_t encode_qkmer_nucleotide(char nucleotide);
DNA *allocate_and_copy_binary(const char *data, int length);
QKMER *allocate_and_copy_qkmer_binary(const char *data, int length);

// Functions to convert data structures to strings
char *data_to_str(const void *data, const char *type);
char *qkmer_to_str(const QKMER *qkmer);

// Functions to compare DNA/Kmer sequences
bool compare_nucleotides(const uint8_t *data1, const uint8_t *data2, int count);
bool execute_comparison(int i, const uint8_t *a, const uint8_t *b);

#endif // UTILS_H