#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief A structure representing a single read from a FASTQ file.
 *
 * A FASTQ read consists of four lines:
 *   1. An identifier line starting with '@' (e.g. "@MYREAD_01").
 *   2. A DNA sequence line consisting of characters like 'A', 'C', 'G', 'T', 'N'.
 *   3. A separator line that typically contains just '+'.
 *   4. A quality score line, which encodes the quality of each base in the sequence line.
 *
 * In this struct:
 * - @p id holds the read identifier (without the '@' character).
 * - @p sequence holds the DNA sequence (e.g., "ACGT...").
 * - @p quality holds the ASCII-encoded quality scores corresponding to each base in @p sequence.
 */
typedef struct {
    char *id;        /**< The read ID, e.g., "MYREAD_01" */
    char *sequence;  /**< The DNA bases for this read, e.g., "ACGTACGT..." */
    char *quality;   /**< The quality scores for each base in @p sequence */
} FastqRead;

/**
 * @brief Removes newline characters from the end of a string.
 *
 * This function checks the last character(s) of a string. If it finds newline ('\n') or
 * carriage return ('\r') characters, it replaces them with the null terminator ('\0').
 * This is useful because lines read from a file using functions like `getline()` often
 * include a trailing newline character that you usually don't want.
 *
 * @param str A C-string that may contain newline characters at the end.
 * @return A pointer to the same string @p str, but with trailing newlines removed.
 */
char* strip_newline(char *str) {
    size_t len = strlen(str);
    while (len > 0 && (str[len-1] == '\n' || str[len-1] == '\r')) {
        str[len-1] = '\0';
        len--;
    }
    return str;
}

/**
 * @brief Reads and parses a single FASTQ record (4 lines) from a file.
 *
 * Each FASTQ record is composed of 4 lines:
 *   1. @ID line: Starts with '@' followed by the read ID.
 *   2. Sequence line: The raw DNA sequence.
 *   3. '+' line: A line with just '+' (sometimes repeated ID, but not always).
 *   4. Quality line: ASCII characters representing the quality scores of each base.
 *
 * This function reads these 4 lines from the given file pointer @p fp. It allocates
 * and returns a `FastqRead*` containing the parsed data. Memory is dynamically allocated
 * for the ID, sequence, and quality strings, so you must free them after use.
 *
 * If the end of file is reached before a complete record is read, or if there's a format
 * issue (e.g., missing '@' line), the function returns NULL.
 *
 * @param fp An open file pointer to a FASTQ file (in read mode).
 * @return A pointer to a `FastqRead` struct if a record is read successfully, or NULL
 *         if no more records or an error occurred.
 */
FastqRead* parse_fastq_read(FILE *fp) {
    FastqRead *r = malloc(sizeof(FastqRead));
    if (!r) {
        fprintf(stderr, "Memory allocation error\n");
        return NULL;
    }
    r->id = NULL;
    r->sequence = NULL;
    r->quality = NULL;

    char *line = NULL;
    size_t len = 0;

    // Line 1: Read ID line (starts with '@')
    if (getline(&line, &len, fp) == -1) {
        // No more data, clean up and return NULL.
        free(r);
        free(line);
        return NULL;
    }
    strip_newline(line);

    // Check if the line starts with '@' as expected
    if (line[0] != '@') {
        fprintf(stderr, "Invalid FASTQ: expected '@' at the start of the first line.\n");
        free(r);
        free(line);
        return NULL;
    }
    // Store the ID without the '@'
    r->id = strdup(line + 1);

    // Line 2: Sequence line
    if (getline(&line, &len, fp) == -1) {
        fprintf(stderr, "Unexpected EOF in sequence line.\n");
        free(r->id);
        free(r);
        free(line);
        return NULL;
    }
    strip_newline(line);
    r->sequence = strdup(line);

    // Line 3: Plus line, should start with '+'
    if (getline(&line, &len, fp) == -1) {
        fprintf(stderr, "Unexpected EOF in '+' line.\n");
        free(r->id);
        free(r->sequence);
        free(r);
        free(line);
        return NULL;
    }
    strip_newline(line);
    if (line[0] != '+') {
        fprintf(stderr, "Invalid FASTQ: expected '+' line.\n");
        free(r->id);
        free(r->sequence);
        free(r);
        free(line);
        return NULL;
    }

    // Line 4: Quality line
    if (getline(&line, &len, fp) == -1) {
        fprintf(stderr, "Unexpected EOF in quality line.\n");
        free(r->id);
        free(r->sequence);
        free(r);
        free(line);
        return NULL;
    }
    strip_newline(line);
    r->quality = strdup(line);

    free(line);

    // Optional check: Sequence and quality should be of equal length
    if (strlen(r->sequence) != strlen(r->quality)) {
        fprintf(stderr, "Warning: sequence and quality lengths differ (ID: %s)\n", r->id);
    }

    return r;
}