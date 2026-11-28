-- K-mer SQL Type and Function Definitions for PostgreSQL

-- ==============================
-- Define the K-mer Type
-- ==============================
-- Create a placeholder type for k-mer. This is needed to allow the subsequent function definitions to reference the k-mer type.
CREATE TYPE kmer;

-- ==============================
-- Input and Output Functions
-- ==============================
-- Register the input function for the k-mer type.
-- This function takes a text input and converts it into the internal k-mer representation.
CREATE FUNCTION kmer_in(cstring) RETURNS kmer
AS 'kmer', 'kmer_in'
    LANGUAGE C IMMUTABLE;

-- Register the output function for the k-mer type.
-- This function takes an internal k-mer representation and converts it to a text output.
CREATE FUNCTION kmer_out(kmer) RETURNS cstring
AS 'kmer', 'kmer_out'
    LANGUAGE C IMMUTABLE;

-- Define the final k-mer type with input and output functions.
-- This step finalizes the type definition after the input/output functions are created.
CREATE TYPE kmer (
                     INTERNALLENGTH = VARIABLE,
                     INPUT = kmer_in,
                     OUTPUT = kmer_out,
                     STORAGE = EXTENDED
                 );

-- ==============================
-- Length Function for K-mer
-- ==============================
-- Define a function to return the length of a k-mer.
CREATE FUNCTION kmer_length(kmer) RETURNS int
AS 'kmer', 'kmer_length'
    LANGUAGE C IMMUTABLE;

-- ==============================
-- Generate K-mers from a DNA Sequence
-- ==============================
-- Define a set-returning function to generate k-mers from a given DNA sequence.
CREATE FUNCTION generate_kmers(dna_sequence dna, k int) RETURNS SETOF kmer
AS 'kmer', 'generate_kmers'
    LANGUAGE C IMMUTABLE;

-- ==============================
-- Equality Function for K-mers
-- ==============================
-- Define an equality operator for k-mers.
-- This is useful to compare if two k-mers are exactly the same.
CREATE FUNCTION kmer_eq(kmer, kmer) RETURNS boolean
AS 'kmer', 'kmer_eq'
    LANGUAGE C IMMUTABLE;

-- Register the equality operator for k-mer type to allow k-mers to be compared in queries.
CREATE OPERATOR = (
    LEFTARG = kmer,
    RIGHTARG = kmer,
    PROCEDURE = kmer_eq
    );

-- ==============================
-- Starts With Function for K-mers
-- ==============================
-- Define a function to check if a k-mer starts with a given prefix.
CREATE FUNCTION starts_with(kmer, kmer) RETURNS boolean
AS 'kmer', 'starts_with'
    LANGUAGE C IMMUTABLE;

-- ==============================
-- Example Usage
-- ==============================
-- Example table to store k-mers for testing purposes.
CREATE TABLE kmer_table (
                            id serial PRIMARY KEY,
                            kmer_value kmer NOT NULL
);

-- Insert an example k-mer into the table
-- INSERT INTO kmer_table (kmer_value) VALUES ('ACGTACGTACGTACGTACGTACGTACGTACGT');
-- Example query to generate all k-mers of length 3 from a DNA sequence
-- SELECT * FROM generate_kmers('ACGTGAC', 3);