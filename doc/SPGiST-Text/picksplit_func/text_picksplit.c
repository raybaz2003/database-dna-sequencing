#include "postgres.h"
#include "access/spgist.h"
#include "access/spgist_private.h"

// Function declarations
static int calculateLongestCommonPrefix(spgPickSplitIn *in, text *text0);
static void extractNodeLabels(spgPickSplitIn *in, spgNodePtr *nodes, int commonLen);
static void sortNodes(spgNodePtr *nodes, int nTuples);
static void emitResults(spgPickSplitOut *out, spgNodePtr *nodes, spgPickSplitIn *in, int commonLen);
static Datum formTextDatum(const char *data, int datalen);
static int cmpNodePtr(const void *a, const void *b);

// Main function
Datum
spg_text_picksplit(PG_FUNCTION_ARGS)
{
    spgPickSplitIn *in = (spgPickSplitIn *) PG_GETARG_POINTER(0);
    spgPickSplitOut *out = (spgPickSplitOut *) PG_GETARG_POINTER(1);
    text *text0 = DatumGetTextPP(in->datums[0]);
    int commonLen;
    spgNodePtr *nodes;

    // Step 1: Calculate the longest common prefix
    commonLen = calculateLongestCommonPrefix(in, text0);

    // Step 2: Set the prefix in the output structure
    if (commonLen == 0)
    {
        out->hasPrefix = false;
    }
    else
    {
        out->hasPrefix = true;
        out->prefixDatum = formTextDatum(VARDATA_ANY(text0), commonLen);
    }

    // Step 3: Extract node labels
    nodes = (spgNodePtr *) palloc(sizeof(spgNodePtr) * in->nTuples);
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
static int
calculateLongestCommonPrefix(spgPickSplitIn *in, text *text0)
{
    int commonLen = VARSIZE_ANY_EXHDR(text0);
    for (int i = 1; i < in->nTuples && commonLen > 0; i++)
    {
        text *texti = DatumGetTextPP(in->datums[i]);
        int tmp = commonPrefix(VARDATA_ANY(text0),
                               VARDATA_ANY(texti),
                               VARSIZE_ANY_EXHDR(text0),
                               VARSIZE_ANY_EXHDR(texti));
        if (tmp < commonLen)
            commonLen = tmp;
    }
    return Min(commonLen, SPGIST_MAX_PREFIX_LENGTH);
}

// Extract node labels for each datum
static void
extractNodeLabels(spgPickSplitIn *in, spgNodePtr *nodes, int commonLen)
{
    for (int i = 0; i < in->nTuples; i++)
    {
        text *texti = DatumGetTextPP(in->datums[i]);
        if (commonLen < VARSIZE_ANY_EXHDR(texti))
            nodes[i].c = *(unsigned char *) (VARDATA_ANY(texti) + commonLen);
        else
            nodes[i].c = -1;  // String is fully common
        nodes[i].i = i;
        nodes[i].d = in->datums[i];
    }
}

// Sort nodes by their label values
static void
sortNodes(spgNodePtr *nodes, int nTuples)
{
    qsort(nodes, nTuples, sizeof(*nodes), cmpNodePtr);
}

// Emit results into the output structure
static void
emitResults(spgPickSplitOut *out, spgNodePtr *nodes, spgPickSplitIn *in, int commonLen)
{
    out->nNodes = 0;
    out->nodeLabels = (Datum *) palloc(sizeof(Datum) * in->nTuples);
    out->mapTuplesToNodes = (int *) palloc(sizeof(int) * in->nTuples);
    out->leafTupleDatums = (Datum *) palloc(sizeof(Datum) * in->nTuples);

    for (int i = 0; i < in->nTuples; i++)
    {
        text *texti = DatumGetTextPP(nodes[i].d);
        Datum leafD;

        // Add a new node label if it is different from the previous one
        if (i == 0 || nodes[i].c != nodes[i - 1].c)
        {
            out->nodeLabels[out->nNodes] = Int16GetDatum(nodes[i].c);
            out->nNodes++;
        }
        
        // Form the leaf datum
        if (commonLen < VARSIZE_ANY_EXHDR(texti))
            leafD = formTextDatum(VARDATA_ANY(texti) + commonLen + 1,
                                  VARSIZE_ANY_EXHDR(texti) - commonLen - 1);
        else
            leafD = formTextDatum(NULL, 0);

        // Assign the leaf datum to the output structure
        out->leafTupleDatums[nodes[i].i] = leafD;
        out->mapTuplesToNodes[nodes[i].i] = out->nNodes - 1;
    }
}

/*
 * Form a text datum from the given not-necessarily-null-terminated string,
 * using short varlena header format if possible
 */
static Datum
formTextDatum(const char *data, int datalen)
{
	char	   *p;

	p = (char *) palloc(datalen + VARHDRSZ);

	if (datalen + VARHDRSZ_SHORT <= VARATT_SHORT_MAX)
	{
		SET_VARSIZE_SHORT(p, datalen + VARHDRSZ_SHORT);
		if (datalen)
			memcpy(p + VARHDRSZ_SHORT, data, datalen);
	}
	else
	{
		SET_VARSIZE(p, datalen + VARHDRSZ);
		memcpy(p + VARHDRSZ, data, datalen);
	}

	return PointerGetDatum(p);
}

/* qsort comparator to sort spgNodePtr structs by "c" */
static int
cmpNodePtr(const void *a, const void *b)
{
	const spgNodePtr *aa = (const spgNodePtr *) a;
	const spgNodePtr *bb = (const spgNodePtr *) b;

	return pg_cmp_s16(aa->c, bb->c);
}
