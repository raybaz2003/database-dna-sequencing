#ifndef FASTQ_PARSER_H
#define FASTQ_PARSER_H

#include <stdio.h>

// Structure representing a single read from a FASTQ file
typedef struct {
    char *id;        // The read ID, e.g., "MYREAD_01"
    char *sequence;  // The DNA bases for this read, e.g., "ACGTACGT..."
    char *quality;   // The quality scores for each base in sequence
} FastqRead;

// Function to remove newline characters from the end of a string
char* strip_newline(char *str);

// Function to read and parse a single FASTQ record from a file
FastqRead* parse_fastq_read(FILE *fp);

#endif // FASTQ_PARSER_H