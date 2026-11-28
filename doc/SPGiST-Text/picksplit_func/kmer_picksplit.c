#include "postgres.h"
#include "access/spgist.h"
#include "access/spgist_private.h"

// Value defined for Text type --> We need to change this to KMER !!!!
#define SPGIST_MAX_PREFIX_LENGTH	Max((int) (BLCKSZ - 258 * 16 - 100), 32)

typedef struct {
    int32 vl_len_;  // Length of the varlena structure
    char data[FLEXIBLE_ARRAY_MEMBER];  // Flexible array for storing up to 32 chars
} KMER;

/* Struct for sorting values in picksplit */
typedef struct spgNodePtr {
	Datum		d;
	int			i;
	int16		c;
} spgNodePtr;

static int calculateLongestCommonPrefix(spgPickSplitIn *in, KMER *kmer0);
static int commonPrefix(const char *a, const char *b, int lena, int lenb);
static Datum formKmerDatum(const char *data, int datalen);
static void extractNodeLabels(spgPickSplitIn *in, spgNodePtr *nodes, int commonLen);
static void sortNodes(spgNodePtr *nodes, int nTuples);
static int cmpNodePtr(const void *a, const void *b);
static void emitResults(spgPickSplitOut *out, spgNodePtr *nodes, spgPickSplitIn *in, int commonLen);

/* The picksplit function is responsible for dividing a set of "leaf" tuples (data points)
 * into multiple "nodes" at a particular level of the index tree.
 */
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
        out->prefixDatum = formKmerDatum(data_to_str(kmer0, "KMER")), commonLen);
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
    int commonLen = VARSIZE_ANY_EXHDR(kmer0);
    // Loop through the input datums
    for (int i=1; i<in->nTuples && commonLen>0; i++) { // Stop if there is no common prefix
        KMER *kmeri = DatumGetPointer(in->datums[i]);
        int tmp = commonPrefix(data_to_str(kmer0, "KMER"),
                               data_to_str(kmeri, "KMER"),
                               commonLen, 
                               VARSIZE_ANY_EXHDR(kmeri));
        if (tmp < commonLen) commonLen = tmp;
    }
    return Min(commonLen, SPGIST_MAX_PREFIX_LENGTH);
}

// Find the length of the common prefix of a and b
static int commonPrefix(const char *a, const char *b, int lena, int lenb) {
	int	i = 0;
	while (i < lena && i < lenb && *a == *b) {
		a++;
		b++;
		i++;
	}
	return i;
}

static Datum formKmerDatum(const char *data, int datalen){
    KMER *kmer; 
    kmer = (KMER *) allocate_and_copy(data, datalen);
    return PointerGetDatum(kmer);
}

static void extractNodeLabels(spgPickSplitIn *in, spgNodePtr *nodes, int commonLen) {
    for (int i=0; i < in->nTuples; i++)  {
        KMER *kmeri = (KMER *) DatumGetPointer(in->datums[i]);
        if (commonLen < VARSIZE_ANY_EXHDR(kmeri)) {
            nodes[i].c = kmeri->data[commonLen];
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
    qsort(nodes, nTuples, sizeof(spgNodePtr), spgNodePtrCmp);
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

static void emitResults(spgPickSplitOut *out, spgNodePtr *nodes, spgPickSplitIn *in, int commonLen) {
    out->nNodes = 0;
    out->nodeLabels = (Datum *) palloc(sizeof(Datum) * in->nTuples);
    out->mapTuplesToNodes = (int *) palloc(sizeof(int) * in->nTuples);
    out->leafTupleDatums = (Datum *) palloc(sizeof(Datum) * in->nTuples);

    for (int i = 0; i < in->nTuples; i++) {
        KMER *kmeri = (KMER *) DatumGetPointer(nodes[i].d);
        Datum leafD;
        // Add a new node label if it is different from the previous one
        if (i == 0 || nodes[i].c != nodes[i - 1].c) {
            out->nodeLabels[out->nNodes] = Int16GetDatum(nodes[i].c);
            out->nNodes++;
        }

        // Form the leaf datum
        if (commonLen < VARSIZE_ANY_EXHDR(kmeri)) {
            leafD = formKmerDatum(data_to_str(kmeri) + commonLen + 1, VARSIZE_ANY_EXHDR(kmeri) - commonLen - 1);
        } else {
            leafD = formKmerDatum(NULL, 0); // Empty leaf datum if the string is fully common
        }

        // Assign the leaf datum to the output structure
        out->leafTupleDatums[nodes[i].i] = leafD;
        out->mapTuplesToNodes[nodes[i].i] = out->nNodes - 1;
    }
}
