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
#include "spgist_utils.h"

// Function declarations for kmer_choose
static void handlePrefix(spgChooseIn *in, spgChooseOut *out, char *inStr, int inSize, int16 *nodeChar, int *commonLen);
static void splitTupleWithPrefix(spgChooseIn *in, spgChooseOut *out, char *prefixStr, int prefixSize, int commonLen);
static void descendToExistingNode(spgChooseIn *in, spgChooseOut *out, char *inStr, int inSize, int16 nodeChar, int i, int commonLen);
static void splitTuple(spgChooseIn *in, spgChooseOut *out);
static void addNode(spgChooseOut *out, int16 nodeChar, int i);

PG_FUNCTION_INFO_V1(kmer_choose);
Datum kmer_choose(PG_FUNCTION_ARGS) {
    // Step 1: Extract input arguments
    spgChooseIn *in = (spgChooseIn *) PG_GETARG_POINTER(0);
    spgChooseOut *out = (spgChooseOut *) PG_GETARG_POINTER(1);

    KMER *inKmer;
    char *inStr;
    int inSize;
    int i;
    int16 nodeChar = 0;
    int commonLen = 0;

    // Step 2: Convert the input datum to a KMER structure and extract the string and size
    inKmer = (KMER *) DatumGetPointer(in->datum);
    inStr = data_to_str(inKmer, "KMER");
    inSize = inKmer->vl_nucleotide_count;

    // Step 3: Handle prefix if there is one
    if (in->hasPrefix) {
        // Check if the prefix is fully consumed, if not, split the tuple
        handlePrefix(in, out, inStr, inSize, &nodeChar, &commonLen);
    } else if (inSize > in->level) {
        // Set nodeChar to the next character in the input string
        nodeChar = *(unsigned char *) (inStr + in->level);
    } else {
        // Mark as a terminal node
        nodeChar = -1;
    }

    // Step 4: Determine how to proceed based on nodeChar
    // Check if the node character is already present in the node labels (child nodes)
    if (searchChar(in->nodeLabels, in->nNodes, nodeChar, &i)) {
        // Step 4.1: If the node character is found, descend to the existing node
        descendToExistingNode(in, out, inStr, inSize, nodeChar, i, commonLen);
    } else if (in->allTheSame) {
        // Step 4.2: Split the tuple if all nodes are the same
        splitTuple(in, out);
    } else {
        // Step 4.3: Add a new node if nodeChar is not found
        addNode(out, nodeChar, i);
    }

    PG_RETURN_VOID();
}

/*
    * Function to find the common prefix between the input k-mer and the prefix
*/
static void handlePrefix(spgChooseIn *in, spgChooseOut *out, char *inStr, int inSize, int16 *nodeChar, int *commonLen) {
    KMER *prefixKmer;
    char *prefixStr;
    int prefixSize;

    // Convert the prefix datum to a KMER structure and extract the string and size
    prefixKmer = (KMER *) DatumGetPointer(in->prefixDatum);
    prefixStr = data_to_str(prefixKmer, "KMER");
    prefixSize = prefixKmer->vl_nucleotide_count;

    // Find the common prefix length between the input string and the prefix string
    *commonLen = commonPrefix(inStr + in->level, prefixStr, inSize - in->level, prefixSize);

    // Determine the node character based on the common prefix length
    if (*commonLen == prefixSize) {
        // If the prefix is fully consumed, set the next node character
        if (inSize - in->level > *commonLen)
            *nodeChar = *(unsigned char *) (inStr + in->level + *commonLen);
        else
            *nodeChar = -1;
    } else {
        // If the prefix is not fully consumed, split the tuple
        splitTupleWithPrefix(in, out, prefixStr, prefixSize, *commonLen);
    }
}

/*
    * Increment the level by the common prefix + 1 if the node character is not -1
    * If there are characters left in the input k-mer, set the rest of the k-mer as the rest datum
    * If there are no characters left in the input k-mer, set the rest datum as NULL
*/
static void 
descendToExistingNode(spgChooseIn *in, spgChooseOut *out, char *inStr, int inSize, int16 nodeChar, int i,
                                  int commonLen) {
    int levelAdd = commonLen; // The number of characters to add to the level (common prefix length)
    out->resultType = spgMatchNode;
    out->result.matchNode.nodeN = i;
    
    // We add 1 to the level if the node character is not -1 (i.e. it is not a leaf node)
    if (nodeChar >= 0)
        levelAdd++;
    
    // Set levelAdd to the increment in level caused by descending through that node
    out->result.matchNode.levelAdd = levelAdd;

    // If there are characters left in the input k-mer, set the rest of the k-mer as the rest datum
    if (inSize - in->level - levelAdd > 0)
        out->result.matchNode.restDatum = formKmerDatum(inStr + in->level + levelAdd,
                                                        inSize - in->level - levelAdd); //TODO: checked ✅
    else // If there are no characters left in the input k-mer, set the rest datum as NULL
        out->result.matchNode.restDatum = formKmerDatum(NULL, 0);
}

// Split the tuple with the given prefix
static void splitTupleWithPrefix(spgChooseIn *in, spgChooseOut *out, char *prefixStr, int prefixSize, int commonLen) {
    out->resultType = spgSplitTuple;

    if (commonLen == 0) {
        out->result.splitTuple.prefixHasPrefix = false;
    } else {
        out->result.splitTuple.prefixHasPrefix = true;
        out->result.splitTuple.prefixPrefixDatum = formKmerDatum(prefixStr, commonLen);
    }
    out->result.splitTuple.prefixNNodes = 1;
    out->result.splitTuple.prefixNodeLabels = (Datum *) palloc(sizeof(Datum));
    out->result.splitTuple.prefixNodeLabels[0] = Int16GetDatum(*(char *) (prefixStr + commonLen));
    out->result.splitTuple.childNodeN = 0;

    if (prefixSize - commonLen == 1) {
        out->result.splitTuple.postfixHasPrefix = false;
    } else {
        out->result.splitTuple.postfixHasPrefix = true;
        out->result.splitTuple.postfixPrefixDatum = formKmerDatum(prefixStr + commonLen + 1, prefixSize - commonLen - 1);
    }
}

// Split the tuple without a prefix
static void splitTuple(spgChooseIn *in, spgChooseOut *out) {
    out->resultType = spgSplitTuple;
    out->result.splitTuple.prefixHasPrefix = in->hasPrefix;
    out->result.splitTuple.prefixPrefixDatum = in->prefixDatum;
    out->result.splitTuple.prefixNNodes = 1;
    out->result.splitTuple.prefixNodeLabels = (Datum *) palloc(sizeof(Datum));
    out->result.splitTuple.prefixNodeLabels[0] = Int16GetDatum(-2);
    out->result.splitTuple.childNodeN = 0;
    out->result.splitTuple.postfixHasPrefix = false;
}

// Add a new node to the SP-GiST tree
static void addNode(spgChooseOut *out, int16 nodeChar, int i) {
    out->resultType = spgAddNode;
    out->result.addNode.nodeLabel = Int16GetDatum(nodeChar);
    out->result.addNode.nodeN = i;
}