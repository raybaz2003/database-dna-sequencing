#ifndef UTILS_H
#define UTILS_H

#include "postgres.h"
#include "fmgr.h"

// Function to validate DNA sequences
void validate_dna_sequence(const char *sequence);
void validate_qkmer_sequence(const char *sequence);
// Function to allocate memory and copy data
void *allocate_and_copy(const char *data, int length);

#endif // UTILS_H