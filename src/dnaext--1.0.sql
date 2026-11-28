-- complain if script is sourced in psql, rather than via CREATE EXTENSION
\echo Use "CREATE EXTENSION dnaext" to load this file. \quit

-----------------------------------------------------------------------
-- DNA type
-----------------------------------------------------------------------

/******************************************************************************
 * Input/Output
 ******************************************************************************/

-- Function to convert a string to a DNA type
CREATE OR REPLACE FUNCTION dna_in(cstring)
    RETURNS dna
AS 'MODULE_PATHNAME'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

-- Function to convert a DNA type to a string
CREATE OR REPLACE FUNCTION dna_out(dna)
    RETURNS cstring
AS 'MODULE_PATHNAME'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE TYPE dna (
                    internallength = variable,
                    input          = dna_in,
                    output         = dna_out,
                    alignment      = double
                );


-----------------------------------------------------------------------
-- Kmer type
-----------------------------------------------------------------------

/******************************************************************************
 * Input/Output
 ******************************************************************************/

-- Function to convert a string to a Kmer type
CREATE FUNCTION kmer_in(cstring)
    RETURNS kmer
AS 'MODULE_PATHNAME', 'kmer_in'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

-- Function to convert a Kmer type to a string
CREATE FUNCTION kmer_out(kmer)
    RETURNS cstring
AS 'MODULE_PATHNAME', 'kmer_out'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE TYPE kmer (
                     internallength = variable,
                     input          = kmer_in,
                     output         = kmer_out,
                     alignment      = double
                 );

/******************************************************************************
 * Other
 ******************************************************************************/

-- Function to generate kmers from a DNA sequence
CREATE FUNCTION generate_kmers(dna_sequence dna, k int)
    RETURNS SETOF kmer
AS 'MODULE_PATHNAME', 'generate_kmers'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

-- Function to check if a Kmer is equal to another
CREATE FUNCTION kmer_eq(kmer, kmer)
    RETURNS boolean
AS 'MODULE_PATHNAME', 'kmer_eq'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR = (
    LEFTARG = kmer,
    RIGHTARG = kmer,
    PROCEDURE = kmer_eq,
    COMMUTATOR = =,
    RESTRICT = eqsel,
    JOIN = eqjoinsel,
    HASHES
    );


-- Function to check if a Kmer starts with another kmer prefix
CREATE FUNCTION starts_with(kmer, kmer)
    RETURNS boolean
AS 'MODULE_PATHNAME', 'starts_with'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR ^@ (
    LEFTARG = kmer,
    RIGHTARG = kmer,
    PROCEDURE = starts_with
    );

-------------------------
-- K-Mer Hash Function --
-------------------------

-- Function to hash a Kmer type
CREATE FUNCTION kmer_hash(kmer)
    RETURNS int
AS 'MODULE_PATHNAME', 'kmer_hash'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

-- Operator class for kmer type to support hashing
CREATE OPERATOR CLASS kmer_ops -- Hash based indexing
DEFAULT FOR TYPE kmer USING hash AS
    -- sets up the kmer type for indexing based on hash values,
    -- which PostgreSQL will use for operations like GROUP BY or DISTINCT.
    OPERATOR 1 = ,
    FUNCTION 1 kmer_hash(kmer);

-------------------------------
-- SP-GiST Support Functions --
-------------------------------

-- SP-GiST Configuration Function
CREATE OR REPLACE FUNCTION kmer_config(internal, internal)
    RETURNS void
AS 'MODULE_PATHNAME', 'kmer_config'
    LANGUAGE C IMMUTABLE STRICT;

-- SP-GiST Choose Function
CREATE OR REPLACE FUNCTION kmer_choose(internal, internal)
    RETURNS void
AS 'MODULE_PATHNAME', 'kmer_choose'
    LANGUAGE C IMMUTABLE STRICT;

-- SP-GiST Pick-Split Function
CREATE OR REPLACE FUNCTION kmer_picksplit(internal, internal)
    RETURNS void
AS 'MODULE_PATHNAME', 'kmer_picksplit'
    LANGUAGE C IMMUTABLE STRICT;

-- SP-GiST Inner Consistent Function
CREATE OR REPLACE FUNCTION kmer_inner_consistent(internal, internal)
    RETURNS void
AS 'MODULE_PATHNAME', 'kmer_inner_consistent'
    LANGUAGE C IMMUTABLE STRICT;

-- SP-GiST Leaf Consistent Function
CREATE OR REPLACE FUNCTION kmer_leaf_consistent(internal, internal)
    RETURNS boolean
AS 'MODULE_PATHNAME', 'kmer_leaf_consistent'
    LANGUAGE C IMMUTABLE STRICT;


/*-- Compression
CREATE OR REPLACE FUNCTION kmer_compress(kmer)
    RETURNS text
AS 'MODULE_PATHNAME', 'kmer_compress'
    LANGUAGE C IMMUTABLE STRICT;*/

-- Operator class for kmer type to support SPGist indexing
-- Create SP-GiST Operator Class for KMER
CREATE OPERATOR CLASS kmer_spgist_ops
    DEFAULT FOR TYPE kmer USING spgist AS
    -- Operators and functions linked to the kmer type
    OPERATOR 3 =, -- Equality operator for k-mers
    OPERATOR 28 ^@, -- Prefix operator for k-mers
    FUNCTION 1 kmer_config(internal, internal),  -- Config function
    FUNCTION 2 kmer_choose(internal, internal),  -- Choose function
    FUNCTION 3 kmer_picksplit(internal, internal),  -- Pick-split function
    FUNCTION 4 kmer_inner_consistent(internal, internal),  -- Inner-consistent function
    FUNCTION 5 kmer_leaf_consistent(internal, internal); -- Leaf-consistent function

-----------------------------------------------------------------------
-- Qkmer type
-----------------------------------------------------------------------

/******************************************************************************
 * Input/Output
 ******************************************************************************/

-- Function to convert a string to a Qkmer type
CREATE OR REPLACE FUNCTION qkmer_in(cstring)
    RETURNS qkmer
AS 'MODULE_PATHNAME', 'qkmer_in'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

-- Function to convert a Qkmer type to a string
CREATE OR REPLACE FUNCTION qkmer_out(qkmer)
    RETURNS cstring
AS 'MODULE_PATHNAME', 'qkmer_out'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE TYPE qkmer (
                      internallength = variable,
                      input          = qkmer_in,
                      output         = qkmer_out,
                      alignment      = double
                  );

/******************************************************************************
 * Other
 ******************************************************************************/

-- Function to check if a Qkmer contains a certain Kmer
CREATE FUNCTION contains(qkmer, kmer)
    RETURNS boolean
AS 'MODULE_PATHNAME', 'contains'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR @> (
    LEFTARG = qkmer,
    RIGHTARG = kmer,
    PROCEDURE = contains
    );

-----------------------------------------------------------------------
-- Common functions
-----------------------------------------------------------------------

-- Number of nucleotides. One C function serves the three types (same header layout);
-- declaring it per type (instead of anyelement) stops it from being called on other types.
CREATE FUNCTION length(dna)
    RETURNS int
AS 'MODULE_PATHNAME', 'length'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION length(kmer)
    RETURNS int
AS 'MODULE_PATHNAME', 'length'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION length(qkmer)
    RETURNS int
AS 'MODULE_PATHNAME', 'length'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

-- Inserts rows and reads a server-side file: volatile, not parallel safe, superuser only.
CREATE FUNCTION load_fastq_data(filename text, maximum_insertions int, table_to_be_filled text) RETURNS int
AS 'MODULE_PATHNAME', 'load_fastq_data'
LANGUAGE C VOLATILE STRICT PARALLEL UNSAFE;

REVOKE ALL ON FUNCTION load_fastq_data(text, int, text) FROM PUBLIC;