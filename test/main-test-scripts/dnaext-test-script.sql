-----------------------
-- Test script for DNA PostgreSQL extension
-----------------------
CREATE EXTENSION IF NOT EXISTS dnaext;

drop table IF exists dna_sequences;
create table dna_sequences (
                               id serial PRIMARY KEY,
                               sequence dna
);

INSERT INTO dna_sequences (sequence) VALUES ('ACGTACGTACGT');
INSERT INTO dna_sequences (sequence) VALUES ('TGCA');
SELECT * FROM dna_sequences;

-- Test script for k-mer PostgreSQL extension

-- ==============================
-- Test: Create a table to store k-mers
-- ==============================
DROP TABLE IF EXISTS kmer_test_table;

CREATE TABLE kmer_test_table (
                                 id serial PRIMARY KEY,
                                 kmer_value kmer NOT NULL
);

-- ==============================
-- Test: Insert K-mers into the table
-- ==============================
-- Insert valid k-mers
INSERT INTO kmer_test_table (kmer_value) VALUES ('ACGTACGTACGTACGTACGTACGTACGTACGT');
INSERT INTO kmer_test_table (kmer_value) VALUES ('TGCATGCA');

-- Attempt to insert an invalid k-mer (expected to throw an error)
-- Uncomment to test failure case:
-- INSERT INTO kmer_test_table (kmer_value) VALUES ('ACGTXACGT');  -- Should fail due to invalid character 'X'

-- Attempt to insert an overly long k-mer (expected to throw an error)
-- Uncomment to test failure case:
-- INSERT INTO kmer_test_table (kmer_value) VALUES ('AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA');  -- Should fail (length exceeds 32)

-- ==============================
-- Test: Retrieve and display k-mers
-- ==============================
SELECT '--- K-mers in kmer_test_table ---';
SELECT * FROM kmer_test_table;

-- ==============================
-- Test: K-mer length calculation
-- ==============================
-- Use length function to verify lengths of stored k-mers
SELECT '--- K-mer Lengths ---';
SELECT id, kmer_value, length(kmer_value) AS length
FROM kmer_test_table;

-- ==============================
-- Test: Equality between K-mers
-- ==============================
-- Use kmer_eq function to compare k-mers
SELECT '--- K-mer Equality ---';
SELECT kmer_eq('ACGTACGT', 'ACGTACGT') AS is_equal;  -- Expected: true
SELECT kmer_eq('ACGTACGT', 'TGCA') AS is_equal;      -- Expected: false

-- ==============================
-- Test: Check if a K-mer starts with a given prefix
-- ==============================
-- Use starts_with function to check if k-mer starts with a given prefix
SELECT '--- K-mer Starts With ---';
SELECT starts_with('ACGTACGTACGT'::kmer, 'ACGT'::kmer) AS starts_with_prefix;  -- Expected: true
SELECT starts_with('ACGTACGTACGT'::kmer, 'TGCA'::kmer) AS starts_with_prefix;  -- Expected: false
-- Test for the operator ^@
SELECT '--- K-mer Starts With Operator ---';
SELECT 'ACGTACGTACGT'::kmer ^@ 'ACG'::kmer AS starts_with_prefix_op; -- Expected: true
SELECT 'ACGTACGTACGT'::kmer ^@ 'TGCA'::kmer AS starts_with_prefix_op; -- Expected: false

-- ==============================
-- Additional Tests for Thorough Coverage
-- ==============================
-- Generate all possible k-mers from a longer sequence
SELECT '--- All Possible K-mers ---';
SELECT * FROM generate_kmers('ACGTACGTGCGT', 4);

-- Attempt to generate k-mers with an invalid length (e.g., k > sequence length)
-- Uncomment to test failure case:
-- SELECT * FROM generate_kmers('ACGT', 10);  -- Should fail

-- ==============================
-- Clean up after tests
-- ==============================
DROP TABLE IF EXISTS kmer_test_table;

-- Test script for Qkmer PostgreSQL extension

-- ==============================
-- Test: Create a table to store Qkmers
-- ==============================
DROP TABLE IF EXISTS qkmer_test_table;

CREATE TABLE qkmer_test_table (
                                  id serial PRIMARY KEY,
                                  qkmer_value qkmer NOT NULL
);

-- ==============================
-- Test: Insert K-mers into the table
-- ==============================
-- Insert valid k-mers
INSERT INTO qkmer_test_table (qkmer_value) VALUES ('NCGTACGTRCGTACGTACNTANGTACGTACGT');
INSERT INTO qkmer_test_table (qkmer_value) VALUES ('TGCATGCA');

-- Attempt to insert an invalid k-mer (expected to throw an error)
-- Uncomment to test failure case:
-- INSERT INTO kmer_test_table (kmer_value) VALUES ('ACGTXACGT');  -- Should fail due to invalid character 'X'

-- ==============================
-- Test: Retrieve and display QKmers
-- ==============================
SELECT '--- QK-mers in qkmer_test_table ---';
SELECT * FROM qkmer_test_table;

-- ==============================
-- Test: QKmer length calculation
-- ==============================
-- Use length function to verify lengths of stored k-mers
SELECT '--- QK-mer Lengths ---';
SELECT id, qkmer_value, length(qkmer_value) AS length
FROM qkmer_test_table;

-- ==============================
-- Test: Equality between K-mers and QK-MERS
-- ==============================
SELECT '--- QK-mer Contains K-mer ---';
SELECT contains('YCGRACGT', 'ACGTACGT') AS is_equal;  -- Expected: false (Y = C or T, not A)
SELECT contains('ACGTARGT', 'ACTG') AS is_equal;      -- Expected: false
-- ==============================
    -- Test : operator "<@" for contains
-- ==============================
SELECT '--- QK-mer Contains K-mer using operator ---';
SELECT 'First between YCGRACGT and ACGTACGT: ';
SELECT 'YCGRACGT'::qkmer @> 'ACGTACGT'::kmer AS is_equal;  -- Expected: false (Y = C or T, not A)
SELECT 'Second between ACTG and ACGTARGT: ';
SELECT 'ACGTARGT'::qkmer @> 'ACTG'::kmer AS is_equal;      -- Expected: false


-- Insert and test very short k-mers
INSERT INTO qkmer_test_table (qkmer_value) VALUES ('R');
INSERT INTO qkmer_test_table (qkmer_value) VALUES ('AYG');
SELECT '--- Very Short QK-mers ---';
SELECT * FROM qkmer_test_table;

-- Test k-mer length function with very short k-mers
SELECT '--- Very Short QK-mer Lengths ---';
SELECT id, qkmer_value, length(qkmer_value) AS length
FROM qkmer_test_table;

-- ==============================
-- Clean up after tests
-- ==============================
DROP TABLE IF EXISTS qkmer_test_table;
DROP EXTENSION IF EXISTS dnaext cascade;