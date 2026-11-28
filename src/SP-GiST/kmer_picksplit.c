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
#include "common/int.h"

#if PG_VERSION_NUM < 170000
/* pg_cmp_s16() was added to common/int.h in PostgreSQL 17 */
static inline int pg_cmp_s16(int16 a, int16 b) { return (int32) a - (int32) b; }
#endif
#include "utils/elog.h"
#include "common/int.h"
#include "mb/pg_wchar.h"
#include "utils/datum.h"
#include "utils/fmgrprotos.h"
#include "utils/pg_locale.h"
#include "utils/varlena.h"
#include "../utils.h"
#include "spgist_utils.h"

// Function declarations for picksplit
static int calculateLongestCommonPrefix(spgPickSplitIn *in, KMER *kmer0);

static void extractNodeLabels(spgPickSplitIn *in, spgNodePtr *nodes, int commonLen);

static void sortNodes(spgNodePtr *nodes, int nTuples);

static int cmpNodePtr(const void *a, const void *b);

static void emitResults(spgPickSplitOut *out, spgNodePtr *nodes, spgPickSplitIn *in, int commonLen);


/* The picksplit function is responsible for dividing a set of "leaf" tuples (data points)
 * into multiple "nodes" at a particular level of the index tree.
 */
PG_FUNCTION_INFO_V1(kmer_picksplit);

Datum
kmer_picksplit(PG_FUNCTION_ARGS) {
    spgPickSplitIn *in = (spgPickSplitIn *) PG_GETARG_POINTER(0);
    spgPickSplitOut *out = (spgPickSplitOut *) PG_GETARG_POINTER(1);
    KMER *kmer0 = (KMER *) DatumGetPointer(in->datums[0]);
    int commonLen;
    spgNodePtr *nodes;

    // Step 1: Calculate the longest common prefix among the input leaf tuples
    commonLen = calculateLongestCommonPrefix(in, kmer0);
    // Step 2: Set the prefix in the output structure
    if (commonLen == 0) {
        out->hasPrefix = false;
    } else {
        out->hasPrefix = true;
        out->prefixDatum = formKmerDatum(data_to_str(kmer0, "KMER"), commonLen);
    }

    // Step 3: Extract node labels
    nodes = (spgNodePtr *) palloc(sizeof(spgNodePtr) * in->nTuples); // Allocate memory for new nodes
    extractNodeLabels(in, nodes, commonLen);

    // Step 4: Sort nodes by labels
    sortNodes(nodes, in->nTuples);

    // Step 5: Emit results
    emitResults(out, nodes, in, commonLen);

    // Cleanup
    pfree(nodes);

    PG_RETURN_VOID();
}

// Calculate the longest common prefix among the input datums
static int calculateLongestCommonPrefix(spgPickSplitIn *in, KMER *kmer0) {
    int commonLen = kmer0->vl_nucleotide_count;
    // Loop through the input datums
    for (int i = 1; i < in->nTuples && commonLen > 0; i++) { // Stop if there is no common prefix
        KMER *kmeri = (KMER *) DatumGetPointer(in->datums[i]);
        int tmp = commonPrefix(data_to_str(kmer0, "KMER"),
                               data_to_str(kmeri, "KMER"),
                               commonLen,
                               kmeri->vl_nucleotide_count);
        if (tmp < commonLen) commonLen = tmp;
    }
    return Min(commonLen, SPGIST_MAX_PREFIX_LENGTH);
}

// This function extracts the node labels from the input datums
static void extractNodeLabels(spgPickSplitIn *in, spgNodePtr *nodes, int commonLen) {
    for (int i = 0; i < in->nTuples; i++) {
        KMER *kmeri = (KMER *) DatumGetPointer(in->datums[i]);
        char *kmeriStr = data_to_str(kmeri, "KMER");

        if (commonLen < kmeri->vl_nucleotide_count) {
            nodes[i].c = kmeriStr[commonLen];
        } else {
            nodes[i].c = -1; // String is fully common
        }
        nodes[i].i = i;
        nodes[i].d = in->datums[i];
    }
}

/*
    * Sort the nodes by their labels. This is crucial for grouping nodes
    * and optimizing binary search operations in SP-GiST indexing.
*/
static void sortNodes(spgNodePtr *nodes, int nTuples) {
    qsort(nodes, nTuples, sizeof(spgNodePtr), cmpNodePtr);
}

/*
 * Comparator function for qsort, used to order spgNodePtr structures
 * by their label value (field 'c'). Returns a negative value if the first
 * label is smaller, zero if they are equal, and a positive value if the
 * first label is larger. This sorting is crucial for grouping nodes
 * and optimizing binary search operations in SP-GiST indexing.
 */
static int cmpNodePtr(const void *a, const void *b) {
    const spgNodePtr *aa = (const spgNodePtr *) a;
    const spgNodePtr *bb = (const spgNodePtr *) b;
    return pg_cmp_s16(aa->c, bb->c);
}

// This function emits the results of the picksplit operation to the output structure
static void emitResults(spgPickSplitOut *out, spgNodePtr *nodes, spgPickSplitIn *in, int commonLen) {
    out->nNodes = 0;
    out->nodeLabels = (Datum *) palloc(sizeof(Datum) * in->nTuples);
    out->mapTuplesToNodes = (int *) palloc(sizeof(int) * in->nTuples);
    out->leafTupleDatums = (Datum *) palloc(sizeof(Datum) * in->nTuples);

    for (int i = 0; i < in->nTuples; i++) {
        KMER *kmeri = (KMER *) DatumGetPointer(nodes[i].d);
        char *kmeriStr = data_to_str(kmeri, "KMER");
        Datum leafD;
        // Add a new node label if it is different from the previous one
        if (i == 0 || nodes[i].c != nodes[i - 1].c) {
            out->nodeLabels[out->nNodes] = Int16GetDatum(nodes[i].c);
            out->nNodes++;
        }

        if (commonLen < kmeri->vl_nucleotide_count) {
            leafD = formKmerDatum(kmeriStr + commonLen + 1, kmeri->vl_nucleotide_count - commonLen - 1);
        } else {
            leafD = formKmerDatum(NULL, 0); // Empty leaf datum if the string is fully common
        }

        // Assign the leaf datum to the output structure
        out->leafTupleDatums[nodes[i].i] = leafD;
        out->mapTuplesToNodes[nodes[i].i] = out->nNodes - 1;
    }
}
