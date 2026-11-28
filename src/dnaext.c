#include "postgres.h" // Core PostgreSQL definitions
#include "fmgr.h" // Function manager interface
#include "utils/builtins.h" // Utility function prototypes
#include "utils/lsyscache.h" // Cache lookup functions
#include "libpq/pqformat.h" // For handling binary input/output
#include "utils/fmgrprotos.h" // Function prototypes for fmgr
#include "utils/elog.h" // Error logging and reporting
#include "utils.h" // Utility functions
#include "funcapi.h" // Support for SRF (Set-Returning Functions)
#include <ctype.h> // Character type functions
#include "access/hash.h" // Include for hash functions
#include "Real-Data/fastq_parser.h" // Include for FASTQ parsing functions
#include "executor/spi.h" // Include for SPI functions - util for fastq_parser
#include "catalog/namespace.h" // For namespace lookup

PG_MODULE_MAGIC;

/* fmgr macros for DNA type */
#define DatumGetDNAP(X)  ((DNA *) DatumGetPointer(X))
#define DNAPGetDatum(X)  PointerGetDatum(X)
#define PG_GETARG_DNA_P(n) DatumGetDNAP(PG_GETARG_DATUM(n))
#define PG_RETURN_DNA_P(x) return DNAPGetDatum(x)

// =============================================================================
// DNA type
// =============================================================================

/** dna_parse
* @param str The DNA sequence to be validated and parsed.
* @return The DNA structure.
*/
static DNA *dna_parse(const char *str) {
    validate_dna_sequence(str);
    return allocate_and_copy_binary(str, strlen(str));
}

/** Convert a string to a DNA structure.
 *
 * @param fcinfo Function call information.
 * @return The DNA structure.
 */
PG_FUNCTION_INFO_V1(dna_in);

Datum dna_in(PG_FUNCTION_ARGS) {
    DNA *dna;
    char *str;

    str = PG_GETARG_CSTRING(0);
    dna = dna_parse(str);
    PG_RETURN_DNA_P(dna);
}

/** Convert a DNA structure to a string.
 *
 * @param dna The DNA structure to convert.
 * @return The string representation of the DNA structure.
 */
PG_FUNCTION_INFO_V1(dna_out);

Datum dna_out(PG_FUNCTION_ARGS) {
    DNA *dna;
    char *result;

    dna = PG_GETARG_DNA_P(0);
    result = data_to_str(dna, "DNA");
    PG_RETURN_CSTRING(result);
}

// =======================================================================
// Kmer type
// =======================================================================

/**
 *
 * @param str The kmer in form of string that has to be validated, encoded and stocked in memory
 * @return the pointer to the address of the allocated memory of the new KMER structure
 */
static KMER *kmer_parse(const char *str) {
    validate_dna_sequence(str);
    return (KMER *) allocate_and_copy_binary(str, strlen(str));
}

/**
 * Convert a string to a KMER structure.
 *
 * @param fcinfo Function call information.
 * @return The KMER structure.
 */
PG_FUNCTION_INFO_V1(kmer_in);

Datum kmer_in(PG_FUNCTION_ARGS) {
    char *str = PG_GETARG_CSTRING(0);
    KMER *kmer = kmer_parse(str);
    PG_RETURN_POINTER(kmer);
}

/**
 * Convert a KMER structure to a string.
 *
 * @param kmer The KMER structure to convert.
 * @return The string representation of the KMER structure.
 */
PG_FUNCTION_INFO_V1(kmer_out);

Datum kmer_out(PG_FUNCTION_ARGS) {
    KMER *kmer = (KMER *) PG_GETARG_POINTER(0);
    char *result = data_to_str(kmer, "KMER");
    PG_RETURN_CSTRING(result);
}

/**
 * Equality testing between KMERs.
 *
 * @param fcinfo Function call information.
 * @return True if the KMERs are equal, false otherwise.
 */
PG_FUNCTION_INFO_V1(kmer_eq);

Datum kmer_eq(PG_FUNCTION_ARGS) {
    KMER *kmer1 = (KMER *) PG_GETARG_POINTER(0);
    KMER *kmer2 = (KMER *) PG_GETARG_POINTER(1);

    uint16_t count1 = kmer1->vl_nucleotide_count;
    uint16_t count2 = kmer2->vl_nucleotide_count;

    bool result;

    // Compare nucleotide counts
    if (count1 != count2) {
        PG_RETURN_BOOL(false);
    }

    // Compare nucleotide-by-nucleotide
    result = compare_nucleotides(kmer1->data, kmer2->data, count1);

    PG_FREE_IF_COPY(kmer1, 0);
    PG_FREE_IF_COPY(kmer2, 1);

    // All nucleotides matched
    PG_RETURN_BOOL(result);
}

/**
 * Generates all possible KMERs of a given length from a DNA sequence.
 *
 * @param fcinfo Function call information.
 * @return A set of KMERs.
 */
PG_FUNCTION_INFO_V1(generate_kmers);

Datum generate_kmers(PG_FUNCTION_ARGS) {
    FuncCallContext *funcctx;
    int32 position;
    DNA *dna_sequence;
    int32 k;
    int32 dna_nucleotide_count = 0;  // Use vl_nucleotide_count for exact nucleotide count
    KMER *kmer;
    MemoryContext oldcontext;
    char *kmer_data;

    if (SRF_IS_FIRSTCALL()) {
        funcctx = SRF_FIRSTCALL_INIT();

        dna_sequence = PG_GETARG_DNA_P(0);  // Get the encoded DNA sequence
        k = PG_GETARG_INT32(1);  // Get the KMER length

        dna_nucleotide_count = dna_sequence->vl_nucleotide_count;  // Get the exact nucleotide count

        if (k <= 0) {
            ereport(ERROR, (errmsg("k must be greater than zero")));
        }
        if (k > dna_nucleotide_count) {
            ereport(ERROR, (errmsg("k cannot be greater than the DNA sequence length")));
        }
        if (k > 32) {
            ereport(ERROR, (errmsg("k-mer length cannot exceed 32 nucleotides")));
        }

        // Calculate the total number of KMERS to generate
        funcctx->max_calls = dna_nucleotide_count - k + 1;

        // Store DNA sequence and KMER length in a single memory block
        oldcontext = MemoryContextSwitchTo(funcctx->multi_call_memory_ctx);
        funcctx->user_fctx = palloc(sizeof(int32) + VARSIZE(dna_sequence));
        memcpy(funcctx->user_fctx, &k, sizeof(int32));  // Store KMER length
        memcpy((char *) funcctx->user_fctx + sizeof(int32), dna_sequence, VARSIZE(dna_sequence));  // Store DNA sequence
        MemoryContextSwitchTo(oldcontext);
    }

    funcctx = SRF_PERCALL_SETUP();

    position = funcctx->call_cntr;  // Current KMER position
    k = *(int32 *) funcctx->user_fctx;  // Retrieve KMER length
    dna_sequence = (DNA *) ((char *) funcctx->user_fctx + sizeof(int32));  // Retrieve DNA sequence

    if (position >= funcctx->max_calls) {
        SRF_RETURN_DONE(funcctx);
    }

    // Generate a KMER starting at the current position
    kmer_data = palloc(k + 1);  // Temporary buffer for KMER extraction
    for (int i = 0; i < k; i++) {
        int global_index = position + i;  // Index of the nucleotide in the DNA sequence
        int byte_index = global_index / 4;  // Which byte the nucleotide resides in
        int bit_offset = (3 - (global_index % 4)) * 2;  // Bit offset within the byte
        uint8_t encoded_nucleotide = (dna_sequence->data[byte_index] >> bit_offset) & 0b11;

        // Decode nucleotide and store in the KMER data
        switch (encoded_nucleotide) {
            case 0b00:
                kmer_data[i] = 'A';
                break;
            case 0b01:
                kmer_data[i] = 'C';
                break;
            case 0b10:
                kmer_data[i] = 'G';
                break;
            case 0b11:
                kmer_data[i] = 'T';
                break;
        }
    }
    kmer_data[k] = '\0';  // Null-terminate the KMER string

    // Encode the KMER and store it in the result
    kmer = (KMER *) allocate_and_copy_binary(kmer_data, k);  // Encode KMER using the optimized function
    pfree(kmer_data);  // Free the temporary buffer

    SRF_RETURN_NEXT(funcctx, PointerGetDatum(kmer));
}

/**
 * Checks if a KMER starts with a given prefix.
 *
 * @param fcinfo Function call information.
 * @return True if the KMER starts with the prefix, false otherwise.
 */
PG_FUNCTION_INFO_V1(starts_with);

Datum starts_with(PG_FUNCTION_ARGS) {
    KMER *kmer = (KMER *) PG_GETARG_POINTER(0);
    KMER *prefix = (KMER *) PG_GETARG_POINTER(1);

    uint16_t kmer_nucleotide_count = kmer->vl_nucleotide_count;
    uint16_t prefix_nucleotide_count = prefix->vl_nucleotide_count;

    bool result;

    // If the prefix is longer than the KMER, it cannot match
    if (prefix_nucleotide_count > kmer_nucleotide_count) {
        PG_RETURN_BOOL(false);
    }

    // Compare nucleotide-by-nucleotide
    result = compare_nucleotides(kmer->data, prefix->data, prefix_nucleotide_count);

    PG_FREE_IF_COPY(kmer, 0);
    PG_FREE_IF_COPY(prefix, 1);

    // All nucleotides in the prefix matched
    PG_RETURN_BOOL(result);
}

/**
 * Hash function for KMER type.
 *
 * @param fcinfo Function call information.
 * @return The hash value of the KMER.
 */
PG_FUNCTION_INFO_V1(kmer_hash);

Datum kmer_hash(PG_FUNCTION_ARGS) {
    KMER *kmer = (KMER *) PG_GETARG_POINTER(0);

    // Hash the string representation
    uint32 hash = DatumGetUInt32(hash_any(kmer->data, VARSIZE_ANY_EXHDR(kmer)));

    PG_RETURN_UINT32(hash);
}

// ==================================================================================
// QKmer type
// ==================================================================================

/*****************************************************************************
 * Postgres functions
 *****************************************************************************/

/**
 *
 * @param str The qkmer in form of string that has to be validated, encoded and stocked in memory
 * @return the pointer to the address of the allocated memory of the new QKMER structure
 */
static QKMER *qkmer_parse(const char *str) {
    validate_qkmer_sequence(str);  // Ensure the QKMER string is valid
    return allocate_and_copy_qkmer_binary(str, strlen(str));  // Use the new binary encoding
}

/** Convert a QKMER structure to a string.
 *
 * @param qkmer The QKMER structure to convert.
 * @return The string representation of the QKMER structure.
 */
PG_FUNCTION_INFO_V1(qkmer_in);

Datum qkmer_in(PG_FUNCTION_ARGS) {
    char *str = PG_GETARG_CSTRING(0);
    QKMER *qkmer;
    qkmer = qkmer_parse(str);  // Parse and encode
    PG_RETURN_POINTER(qkmer);
}

/** Convert a QKMER structure to a string.
 *
 * @param qkmer The QKMER structure to convert.
 * @return The string representation of the QKMER structure.
 */
PG_FUNCTION_INFO_V1(qkmer_out);

Datum qkmer_out(PG_FUNCTION_ARGS) {
    QKMER *qkmer = (QKMER *) PG_GETARG_POINTER(0);
    char *result = qkmer_to_str(qkmer);  // Decode QKMER to string
    PG_RETURN_CSTRING(result);
}

bool qkmer_accepts_kmer_nucleotide(uint8_t qkmer_nucleotide, uint8_t kmer_nucleotide);

/**
 * Compare a QKMER with a KMER.
 *
 * @param qkmer The QKMER structure.
 * @param kmer The KMER structure.
 * @return True if the QKMER contains the KMER, false otherwise.
 */
static int qkmer_kmer_comp(QKMER *qkmer, KMER *kmer) {
    int qkmer_count = qkmer->vl_nucleotide_count;
    int kmer_count = kmer->vl_nucleotide_count;

    if (qkmer_count != kmer_count) {
        return 0;  // Mismatch in lengths
    }

    for (int i = 0; i < qkmer_count; i++) {
        int qkmer_byte_index = i / 2;
        int qkmer_bit_offset = (1 - (i % 2)) * 4;
        uint8_t qkmer_nucleotide = (qkmer->data[qkmer_byte_index] >> qkmer_bit_offset) & 0b1111;

        int kmer_byte_index = i / 4;
        int kmer_bit_offset = (3 - (i % 4)) * 2;
        uint8_t kmer_nucleotide = (kmer->data[kmer_byte_index] >> kmer_bit_offset) & 0b11;

        if (!qkmer_accepts_kmer_nucleotide(qkmer_nucleotide, kmer_nucleotide)) {
            return 0;
        }
    }
    return 1;  // Match
}

// Helper function to check if a QKMER nucleotide accepts a KMER nucleotide
bool qkmer_accepts_kmer_nucleotide(uint8_t qkmer_nucleotide, uint8_t kmer_nucleotide) {
    switch (kmer_nucleotide) {
        case 0b00:  // 'A'
            return qkmer_nucleotide & 0b0001;
        case 0b01:  // 'C'
            return qkmer_nucleotide & 0b0010;
        case 0b10:  // 'G'
            return qkmer_nucleotide & 0b0100;
        case 0b11:  // 'T'
            return qkmer_nucleotide & 0b1000;
        default:
            return false; // Unexpected error
    }
}


/** Equality testing between QKMERs.
 *
 * @param fcinfo Function call information.
 * @return True if the QKMERs are equal, false otherwise.
 */
PG_FUNCTION_INFO_V1(contains);

Datum contains(PG_FUNCTION_ARGS) {
    QKMER *qkmer = (QKMER *) PG_GETARG_POINTER(0);
    KMER *kmer = (KMER *) PG_GETARG_POINTER(1);

    int result = qkmer_kmer_comp(qkmer, kmer);  // Compare QKMER and KMER
    PG_FREE_IF_COPY(qkmer, 0);
    PG_FREE_IF_COPY(kmer, 1);
    PG_RETURN_BOOL(result);
}

// =======================================================================
// Common functions
// =======================================================================

/**
 * Get the length of a DNA sequence.
 *
 * @param fcinfo Function call information.
 * @return The length of the DNA sequence.
 */
PG_FUNCTION_INFO_V1(length);

Datum length(PG_FUNCTION_ARGS) {
    DNA *dna;
    dna = PG_GETARG_DNA_P(0);
    PG_RETURN_INT32(dna->vl_nucleotide_count);
}

/**
* @brief Load FASTQ data into dna_sequences table.
*
* Usage:
*    SELECT load_fastq_data(max_insertions, filename, table_name);
*
* Warning:
*    The filename should be first copied to \"/var/lib/postgresql/17/main\" before running this function.
*
* Steps:
*   - Connect to SPI (Postgres internal SQL interface).
*   - Open the FASTQ file.
*   - For each read, run an INSERT statement.
*   - Return the number of inserted rows.
*/
PG_FUNCTION_INFO_V1(load_fastq_data);

Datum
load_fastq_data(PG_FUNCTION_ARGS) {
    // Get the filename from the function's argument
    text *filename_t = PG_GETARG_TEXT_PP(0);
    int max_insertions = PG_GETARG_INT32(1);
    char *table = text_to_cstring(PG_GETARG_TEXT_PP(2));
    char *filename = text_to_cstring(filename_t);

    FILE *fp = fopen(filename, "r");

    if (!fp) {
        ereport(ERROR,
                (errcode_for_file_access(),
                        errmsg("Could not open FASTQ file: %s", filename)));
    }

    // Connect to SPI
    if (SPI_connect() != SPI_OK_CONNECT) {
        fclose(fp);
        ereport(ERROR, (errmsg("SPI_connect failed")));
    }

    FastqRead *read_ptr = NULL;
    int inserted_count = 0;

    // Get the OID of the DNA type
    Oid dna_oid = TypenameGetTypid("dna");

    while ((read_ptr = parse_fastq_read(fp)) != NULL && inserted_count < max_insertions) {
        // Check first if the DNA sequence contains an "N" letter. If it's the case, neglect this sequence, and pass to the one after.
        if (strchr(read_ptr->sequence, 'N') != NULL) {
            free(read_ptr->id);
            free(read_ptr->sequence);
            free(read_ptr->quality);
            free(read_ptr);
            continue;
        }

        // Convert the sequence to a DNA structure
        DNA *dna_seq = dna_parse(read_ptr->sequence);

        // Side note: id and quality are presen²t in the FASTQ file, but we are not using them in this function
        /*// Construct SQL using quote_literal_cstr to prevent SQL injection
        char *quoted_id = quote_literal_cstr(read_ptr->id);
        char *quoted_qual = quote_literal_cstr(read_ptr->quality);*/

        // Use SPI_execp to pass the DNA structure as a parameter
        Oid argtypes[1] = {/*TEXTOID,*/ dna_oid/*, TEXTOID*/};
        Datum values[1] = {/*CStringGetTextDatum(quoted_id), */
                DNAPGetDatum(dna_seq)/*, CStringGetTextDatum(quoted_qual)*/};
        char nulls[1] = {/*' ',*/ ' '/*, ' '*/};

        SPIPlanPtr plan = SPI_prepare(psprintf("INSERT INTO %s (dna_seq) VALUES ($1)", quote_identifier(table)), 1,
                                      argtypes);
        int ret = SPI_execute_plan(plan, values, nulls, false, 0);

        /*pfree(quoted_id);
        pfree(quoted_qual);*/
        pfree(dna_seq);

        // Free read memory
        free(read_ptr->id);
        free(read_ptr->sequence);
        free(read_ptr->quality);
        free(read_ptr);

        if (ret != SPI_OK_INSERT) {
            SPI_finish();
            fclose(fp);
            ereport(ERROR, (errmsg("Failed to insert FASTQ read into table")));
        }

        inserted_count++;
    }

    SPI_finish();
    fclose(fp);

    PG_RETURN_INT32(inserted_count);
}