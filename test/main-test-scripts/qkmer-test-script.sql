-- Test script for k-mer PostgreSQL extension
CREATE EXTENSION IF NOT EXISTS dnaext;
-- ==============================
-- Test: Create a table to store k-mers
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

-- Attempt to insert an overly long k-mer (expected to throw an error)
-- Uncomment to test failure case:
-- INSERT INTO kmer_test_table (kmer_value) VALUES ('AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA');  -- Should fail (length exceeds 32)

-- ==============================
-- Test: Retrieve and display k-mers
-- ==============================
SELECT '--- QK-mers in qkmer_test_table ---';
SELECT * FROM qkmer_test_table;

-- ==============================
-- Test: K-mer length calculation
-- ==============================
-- Use kmer_length function to verify lengths of stored k-mers

SELECT '--- QK-mer Lengths ---';
SELECT id, qkmer_value, length(qkmer_value) AS qkmer_length
FROM qkmer_test_table;

-- ==============================
-- Test: Equality between K-mers and QK-MERS
-- ==============================
-- Use kmer_eq function to compare k-mers
SELECT '--- QK-mer Contains K-mer ---';
SELECT 'First between YCGRACGT and CCGGACGT: ';
SELECT contains('YCGRACGT', 'CCGGACGT') AS is_equal;  -- Expected: true
SELECT 'Second between ACGTARGT and ACTG: ';
SELECT contains('ACGTARGT', 'ACTG') AS is_equal;      -- Expected: false

-- ==============================
    -- Test : operator "<@" for contains
-- ==============================
SELECT '--- QK-mer Contains K-mer using operator ---';
SELECT 'First between YCGRACGT and CCGGACGT: ';
SELECT 'YCGRACGT'::qkmer @> 'CCGGACGT'::kmer AS is_equal;  -- Expected: true
SELECT 'Second between ACGTARGT and ACTG: ';
SELECT 'ACGTARGT'::qkmer @> 'ACTG'::kmer AS is_equal;      -- Expected: false

-- Insert and test very short k-mers
SELECT '--- Inserting very short QK-mers ---';
INSERT INTO qkmer_test_table (qkmer_value) VALUES ('R');
INSERT INTO qkmer_test_table (qkmer_value) VALUES ('AYG');
SELECT * FROM qkmer_test_table;

-- Test k-mer length function with very short k-mers
SELECT '--- Very Short QK-mer Lengths ---';
SELECT id, qkmer_value, length(qkmer_value) AS qkmer_length
FROM qkmer_test_table;

-- ==============================
-- Test: contains function and @> operator
-- ==============================
-- Create a table to store kmers
DROP TABLE IF EXISTS kmers;
CREATE TABLE kmers (
    id serial PRIMARY KEY,
    kmer_value kmer NOT NULL
);

-- Insert valid kmers
INSERT INTO kmers (kmer_value) VALUES ('ACGT');
INSERT INTO kmers (kmer_value) VALUES ('TGCA');

-- Test contains function
SELECT '--- Testing contains function ---';
SELECT * FROM kmers WHERE contains('ANGT', kmer_value);  -- Expected: no match (length mismatch)
SELECT * FROM kmers WHERE contains('TGCA', kmer_value);   -- Expected: match

-- Test @> operator
SELECT '--- Testing @> operator ---';
SELECT * FROM kmers WHERE 'ANGT'::qkmer @> kmer_value;  -- Expected: no match (length mismatch)
SELECT * FROM kmers WHERE 'TGCA'::qkmer @> kmer_value;   -- Expected: match

-- ==============================
-- Clean up after tests
-- ==============================
DROP TABLE IF EXISTS qkmer_test_table;
DROP TABLE IF EXISTS kmers;
DROP EXTENSION IF EXISTS dnaext cascade;

-- Uninstall extensions if you no longer need them
-- DROP EXTENSION IF EXISTS kmer;
-- DROP EXTENSION IF EXISTS dna;