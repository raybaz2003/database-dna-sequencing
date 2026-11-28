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

PG_FUNCTION_INFO_V1(kmer_config);
Datum
kmer_config(PG_FUNCTION_ARGS) {
    spgConfigIn *cfg_in = (spgConfigIn *) PG_GETARG_POINTER(0);
    spgConfigOut *cfg_out = (spgConfigOut *) PG_GETARG_POINTER(1);

    cfg_out->prefixType = cfg_in->attType;    // Use attribute type as prefix type (k-mer)
    cfg_out->labelType = INT2OID;             // Label type is INT2OID (nucleotide character)
    cfg_out->leafType = cfg_in->attType;      // Leaf nodes are k-mer types

    cfg_out->canReturnData = true;            // Leaf nodes store actual k-mer data
    cfg_out->longValuesOK = false;            // Fixed manageable length (max 32 characters)

    PG_RETURN_VOID();
}
