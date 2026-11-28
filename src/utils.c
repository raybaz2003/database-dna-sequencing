#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "postgres.h"
#include "fmgr.h"
#include "utils/elog.h"
#include "utils.h"
#if PG_VERSION_NUM >= 160000
#include "varatt.h" // Added to use VARSIZE_ANY_EXHDR for PostgreSQL 16 or above
#endif

// Function to validate DNA sequences
/**
 * validate_dna_sequence - Validates a given DNA sequence.
 *
 * This function takes a DNA sequence as input, converts it to uppercase,
 * and checks if it contains only valid DNA nucleotides (A, C, G, T).
 * If an invalid character is found, an error is reported.
 *
 * @param sequence: The DNA sequence to be validated.
 *
 * Memory is allocated for the uppercase sequence and freed after validation.
 *
 * Errors:
 * - Raises an error if the sequence contains invalid characters.
 */
void validate_dna_sequence(const char *sequence) {
    int length = strlen(sequence);
    char *upper_sequence = palloc(length + 1);  // Allocate memory for uppercase sequence

    for (int i = 0; i < length; i++) {
        upper_sequence[i] = pg_toupper((unsigned char)sequence[i]);
    }
    upper_sequence[length] = '\0';  // Null-terminate the string

    // Validation loop
    for (int i = 0; i < length; i++) {
        if (upper_sequence[i] != 'A' && upper_sequence[i] != 'C' && upper_sequence[i] != 'G' && upper_sequence[i] != 'T') {
            ereport(ERROR, (errcode(ERRCODE_INVALID_TEXT_REPRESENTATION),
                            errmsg("Invalid DNA sequence: %s", sequence)));
        }
    }

    pfree(upper_sequence);  // Free the allocated memory
}

void validate_qkmer_sequence(const char *sequence){
    while (*sequence){
        if (*sequence != 'A' && *sequence != 'C' && *sequence != 'G' && *sequence != 'T' &&
            *sequence != 'M' && *sequence != 'R' && *sequence != 'Y' && *sequence != 'N' &&
            *sequence != 'S' && *sequence != 'W' && *sequence != 'K' && *sequence != 'V' &&
            *sequence != 'H' && *sequence != 'D' && *sequence != 'B'){
            ereport(ERROR, (errcode(ERRCODE_INVALID_TEXT_REPRESENTATION),
                    errmsg("Invalid qkmer sequence: %s", sequence)));
        }
        sequence++;
    }
}


/**
 * encode_nucleotide returns a number for each accepted nucleotide in DNA and KMER in order to allocate memory for it later
 *
 * @param nucleotide the character in the dna or kmer that has to be encoded.
 * @return the uint8_t value of the nucleotide received or an error if the nucleotide is not accepted
 */
uint8_t
encode_nucleotide(char nucleotide)
{
    switch (nucleotide)
    {
        case 'A': return 0;
        case 'C': return 1;
        case 'G': return 2;
        case 'T': return 3;
        default:
            ereport(ERROR, (errcode(ERRCODE_INVALID_TEXT_REPRESENTATION),
                errmsg("Invalid nucleotide: %c", nucleotide)));
            return 0;  // This will never be reached
    }
}

/**
 * encode_qkmer_nucleotide returns a number for each accepted nucleotide in QKMER in order to allocate memory for it later
 *
 * @param nucleotide the character in the dna or kmer that has to be encoded.
 * @return the uint8_t value of the nucleotide received or an error if the nucleotide is not accepted
 */
uint8_t
encode_qkmer_nucleotide(char nucleotide)
{
    switch (nucleotide)
    {
        case 'A': return 1;
        case 'C': return 2;
        case 'M': return 3;
        case 'G': return 4;
        case 'R': return 5;
        case 'S': return 6;
        case 'V': return 7;
        case 'T': return 8;
        case 'W': return 9;
        case 'Y': return 10;
        case 'H': return 11;
        case 'K': return 12;
        case 'D': return 13;
        case 'B': return 14;
        case 'N': return 15;
        default:
            ereport(ERROR, (errcode(ERRCODE_INVALID_TEXT_REPRESENTATION),
                    errmsg("Invalid nucleotide: %c", nucleotide)));
            return 0;  // This will never be reached
    }
}

/**
 * allocate_and_copy_binary - Allocates memory and copies DNA data with binary encoding.
 *
 * This function allocates memory for a given length of DNA data, encodes the DNA data into a binary format,
 * and copies the encoded data into the allocated memory. Each byte stores 4 nucleotides.
 *
 * @param data: The DNA data to be copied.
 * @param length: The length of the DNA data to be copied.
 *
 * @return A pointer to the allocated memory containing the encoded DNA data.
 */
DNA * allocate_and_copy_binary(const char *data, int length) {
    int encoded_length = (length + 3) / 4;  // Each byte stores 4 nucleotides. The +3 rounds up to the nearest byte

    DNA *result = (DNA *) palloc(VARHDRSZ + sizeof(uint16_t) + encoded_length);
    SET_VARSIZE(result, VARHDRSZ + sizeof(uint16_t) + encoded_length);  // Include nucleotide count in total size
    // Store the nucleotide count
    result->vl_nucleotide_count = length;

    // Encode the data
    for (int i = 0; i < length; i++) {
        int byte_index = i / 4;
        int bit_offset = 6 - (i % 4) * 2;

        uint8_t encoded_nucleotide_int = encode_nucleotide(data[i]);  // Convert nucleotide to integer
        uint8_t two_bits = encoded_nucleotide_int & 0b11;  // Keep only the two least significant bits
        uint8_t shifted_bits = two_bits << bit_offset;
        uint8_t mask;
        switch (i % 4) {
            case 0: mask = 0b00111111; break;
            case 1: mask = 0b11001111; break;
            case 2: mask = 0b11110011; break;
            case 3: mask = 0b11111100; break;
        }
        result->data[byte_index] &= mask;  // Clear the target bits
        result->data[byte_index] |= shifted_bits;  // Set the encoded bits
    }
    return result;
}

/**
 * allocate_and_copy_qkmer_binary - Allocates memory and copies QKMER data with binary encoding.
 *
 * This function allocates memory for a given length of DNA data, encodes the DNA data into a binary format,
 * and copies the encoded data into the allocated memory. Each byte stores 2 nucleotides instead of 4 compared to
 * the normal allocate_and_copy_binary function
 *
 * @param data string to encode
 * @param length lenght if the data string
 * @return
 */
QKMER *allocate_and_copy_qkmer_binary(const char *data, int length) {
    int encoded_length = (length + 1) / 2;  // Round up to the nearest byte, each byte stores 2 nucleotides
    QKMER *result = (QKMER *) palloc(VARHDRSZ + sizeof(uint16_t) + encoded_length);
    SET_VARSIZE(result, VARHDRSZ + sizeof(uint16_t) + encoded_length);  // Include nucleotide count in total size

    // Store the nucleotide count
    result->vl_nucleotide_count = length;

    for (int i = 0; i < length; i++) {
        int byte_index = i / 2;
        int bit_offset = (1 - (i % 2)) * 4;  // 0 for the first nucleotide in the pair, 4 for the second
        uint8_t encoded_nucleotide_int = encode_qkmer_nucleotide(data[i]);
        uint8_t four_bits = encoded_nucleotide_int & 0b1111;
        uint8_t shifted_bits = four_bits << bit_offset;
        uint8_t mask;
        if (i % 2 == 0) {
            mask = 0b00001111;
        } else {
            mask = 0b11110000;
        }
        result->data[byte_index] &= mask;
        result->data[byte_index] |= shifted_bits;
    }
    return result;
}

/**
 * Converts a DNA or KMER structure to a string.
 *
 * @param data the data structure that has to be converted back into a string
 * @param type the type of the data structure (either "DNA" or "KMER")
 * @return the string value of the data structure
 */
char * data_to_str(const void *data, const char *type)
{
    const DNA *dna;
    char *result;
    int nucleotide_count;

    if (data == NULL) {
        ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
                        errmsg("Invalid %s data structure", type)));
        return NULL;
    }

    // Cast the input data to a DNA structure
    dna = (const DNA *)data;
    nucleotide_count = dna->vl_nucleotide_count;  // Access the nucleotide count

    // Allocate memory for the resulting string
    result = (char *) palloc(nucleotide_count + 1); // +1 for null-terminator
    SET_VARSIZE(result, nucleotide_count + 1);


    for (int i = 0; i < nucleotide_count; i++) {
        int byte_index = i / 4;  // Index of the byte containing this nucleotide
        int bit_offset = (3 - (i % 4)) * 2;  // Bit offset within the byte
        uint8_t encoded_nucleotide = (dna->data[byte_index] >> bit_offset) & 0b11;  // Access encoded nucleotide
        switch (encoded_nucleotide) {
            case 0b00: result[i] = 'A'; break;
            case 0b01: result[i] = 'C'; break;
            case 0b10: result[i] = 'G'; break;
            case 0b11: result[i] = 'T'; break;
            default:
                return NULL;
        }
    }

    result[nucleotide_count] = '\0';  // Null-terminate the string
    return result;
}

/**
 * Converts a QKMER structure to a string.
 *
 * @param qkmer the QKMER structure that has to be converted back into a string
 * @return the string value of the QKMER structure
 */
char * qkmer_to_str(const QKMER *qkmer)
{
    int nucleotide_count;
    char *result;

    if (qkmer == NULL) {
        return NULL;
    }

    nucleotide_count = qkmer->vl_nucleotide_count;  // Exact number of nucleotides
    result = (char *) palloc(nucleotide_count + 1);  // Allocate string memory

    for (int i = 0; i < nucleotide_count; i++) {
        int byte_index = i / 2;  // Each byte stores 2 nucleotides
        int bit_offset = (1 - (i % 2)) * 4;  // High (4 bits) or low (4 bits)
        uint8_t encoded_nucleotide = (qkmer->data[byte_index] >> bit_offset) & 0b1111;

        // Decode the nucleotide
        switch (encoded_nucleotide) {
            case 0b0001: result[i] = 'A'; break;
            case 0b0010: result[i] = 'C'; break;
            case 0b0100: result[i] = 'G'; break;
            case 0b1000: result[i] = 'T'; break;
            case 0b0011: result[i] = 'M'; break;
            case 0b0101: result[i] = 'R'; break;
            case 0b0110: result[i] = 'S'; break;
            case 0b1001: result[i] = 'W'; break;
            case 0b1010: result[i] = 'Y'; break;
            case 0b1100: result[i] = 'K'; break;
            case 0b0111: result[i] = 'V'; break;
            case 0b1011: result[i] = 'H'; break;
            case 0b1101: result[i] = 'D'; break;
            case 0b1110: result[i] = 'B'; break;
            case 0b1111: result[i] = 'N'; break;
            default:
                return NULL;
        }
    }

    result[nucleotide_count] = '\0';  // Null-terminate the string
    return result;
}

/**
 * Compares two DNA or KMER structures nucleotide by nucleotide.
 *
 * @param data1 the first DNA or KMER structure to compare
 * @param data2 the second DNA or KMER structure to compare
 * @param count the number of nucleotides to compare
 * @return true if the nucleotides match, false otherwise
 */
bool compare_nucleotides(const uint8_t *data1, const uint8_t *data2, int count) {
    for (int i = 0; i < count; i++) {
        if (!execute_comparison(i, data1, data2)) return false;
    }
    return true;
}

/**
 * Executes the comparison of two nucleotides.
 *
 * @param i the index of the nucleotide to compare
 * @param data1 the first DNA or KMER structure to compare
 * @param data2 the second DNA or KMER structure to compare
 * @return true if the nucleotides match, false otherwise
 */
bool execute_comparison(int i, const uint8_t *data1, const uint8_t *data2){
    int byte_index1 = i / 4;
    int bit_offset1 = (3 - (i % 4)) * 2;
    uint8_t nucleotide1 = (data1[byte_index1] >> bit_offset1) & 0b11;

    int byte_index2 = i / 4;
    int bit_offset2 = (3 - (i % 4)) * 2;
    uint8_t nucleotide2 = (data2[byte_index2] >> bit_offset2) & 0b11;

    return nucleotide1 == nucleotide2;
}