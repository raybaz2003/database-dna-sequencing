#ifndef SPGIST_UTILS_H
#define SPGIST_UTILS_H

#if PG_VERSION_NUM >= 160000
#include "varatt.h" // Added to use VARSIZE_ANY_EXHDR for PostgreSQL 16 or above
#endif

#define SPGIST_MAX_PREFIX_LENGTH Max((int) (BLCKSZ - 258 * 16 - 100), 32)

typedef struct spgNodePtr {
    Datum d;
    int i;
    int16 c;
} spgNodePtr;

int commonPrefix(const char *a, const char *b, int lena, int lenb);
bool searchChar(Datum *nodeLabels, int nNodes, int16 c, int *i);
Datum formKmerDatum(const char *data, int len);

#endif // SPGIST_UTILS_H