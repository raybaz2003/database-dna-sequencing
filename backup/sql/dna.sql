-- complain if script is sourced in psql, rather than via CREATE EXTENSION
\echo Use "CREATE EXTENSION dna" to load this file. \quit

/******************************************************************************
 * Input/Output
 ******************************************************************************/

CREATE OR REPLACE FUNCTION dna_in(cstring)
    RETURNS dna
    AS 'MODULE_PATHNAME'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION dna_out(dna)
    RETURNS cstring
    AS 'MODULE_PATHNAME'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION dna_recv(internal)
    RETURNS dna
    AS 'MODULE_PATHNAME'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION dna_send(dna)
    RETURNS bytea
    AS 'MODULE_PATHNAME'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE TYPE dna (
    internallength = variable,
    input          = dna_in,
    output         = dna_out,
    receive        = dna_recv,
    send           = dna_send,
    alignment      = double
);

CREATE OR REPLACE FUNCTION dna(text)
    RETURNS dna
    AS 'MODULE_PATHNAME', 'dna_cast_from_text'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OR REPLACE FUNCTION text(dna)
    RETURNS text
    AS 'MODULE_PATHNAME', 'dna_cast_to_text'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE CAST (text as dna) WITH FUNCTION dna(text) AS IMPLICIT;
CREATE CAST (dna as text) WITH FUNCTION text(dna);


/******************************************************************************
 * Other
 ******************************************************************************/

CREATE FUNCTION dna_length(dna)
    RETURNS int
    AS 'MODULE_PATHNAME', 'dna_length'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Operators (functions)
 ******************************************************************************/

CREATE FUNCTION dna_eq(dna, dna)
    RETURNS boolean
    AS 'MODULE_PATHNAME', 'dna_eq'
    LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

-- CREATE FUNCTION dna_ne(dna, dna)
--     RETURNS boolean
--     AS 'MODULE_PATHNAME', 'dna_ne'
--     LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Concatenation
 ******************************************************************************/

-- CREATE FUNCTION dna_concat(dna, dna)
--     RETURNS dna
--     AS 'MODULE_PATHNAME', 'dna_concat'
--     LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Operators (operators)
 ******************************************************************************/

CREATE OPERATOR = (
  LEFTARG = dna,
  RIGHTARG = dna,
  PROCEDURE = dna_eq,
  COMMUTATOR = =,
  NEGATOR = <>,
  RESTRICT = eqsel,
  JOIN = eqjoinsel
);

-- CREATE OPERATOR != (
--     PROCEDURE = dna_ne,
--     LEFTARG  = dna,
--     RIGHTARG = dna
-- );