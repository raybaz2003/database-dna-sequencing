#include "postgres.h"
#include "access/spgist_private.h"
#include "access/spgist.h"
#include "access/itup.h"
#include "access/htup_details.h"
#include "catalog/pg_type.h"
#include "utils/builtins.h"
#include "utils/memutils.h"
#include "utils/lsyscache.h"
#include "access/stratnum.h"
#include "utils/elog.h"
#include "common/int.h"
#include "mb/pg_wchar.h"
#include "utils/datum.h"
#include "utils/fmgrprotos.h"
#include "utils/pg_locale.h"
#include "utils/varlena.h"
#include "../utils.h"

#if PG_VERSION_NUM >= 160000
#include "varatt.h" // Added to use VARSIZE_ANY_EXHDR for PostgreSQL 16 or above
#endif

// Value defined for Text type --> We need to change this to KMER !!!!
#define SPGIST_MAX_PREFIX_LENGTH    Max((int) (BLCKSZ - 258 * 16 - 100), 32)

/* Struct for sorting values in picksplit */
typedef struct spgNodePtr {
    Datum d;
    int i;
    int16 c;
} spgNodePtr;

// Function declarations
int commonPrefix(const char *a, const char *b, int lena, int lenb);
bool searchChar(Datum *nodeLabels, int nNodes, int16 c, int *i);
Datum formKmerDatum(const char *data, int len);

// Find the length of the common prefix of a and b
int commonPrefix(const char *a, const char *b, int lena, int lenb) {
    int i = 0;
    while (i < lena && i < lenb && *a == *b) {
        a++;
        b++;
        i++;
    }
    return i;
}

/*
 * Binary search an array of int16 datums for a match to c
 *
 * On success, *i gets the match location; on failure, it gets where to insert
 */
bool searchChar(Datum *nodeLabels, int nNodes, int16 c, int *i) {
    int StopLow = 0, StopHigh = nNodes;

    // Binary search among the node labels (child nodes)
    while (StopLow < StopHigh) {
        int StopMiddle = (StopLow + StopHigh) >> 1;
        int16 middle = DatumGetInt16(nodeLabels[StopMiddle]);

        if (c < middle)
            StopHigh = StopMiddle;
        else if (c > middle)
            StopLow = StopMiddle + 1;
        else {
            *i = StopMiddle;
            return true;
        }
    }

    *i = StopHigh;
    return false;
}

// Create a KMER datum from a string
Datum formKmerDatum(const char *data, int datalen) {
    KMER *kmer;
    kmer = (KMER *) allocate_and_copy_binary(data, datalen);
    return PointerGetDatum(kmer);
}