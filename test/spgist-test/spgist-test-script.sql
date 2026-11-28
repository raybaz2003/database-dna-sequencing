-- Test script for forcing deeper SP-GiST function calls
-- Set the logging level to DEBUG1 for the current session
SET client_min_messages TO DEBUG1;
SET log_min_messages TO DEBUG1;

-- Step 6: Set configuration parameters to favor index scans
SET enable_bitmapscan = off;
SET enable_seqscan = off;

-- Step 0: Drop the extension and related objects if they exist
DROP EXTENSION IF EXISTS dnaext CASCADE;

-- Step 1: Create required data types and functions (assuming dnaext is already loaded)
CREATE EXTENSION dnaext;

-- Step 2: Create a table to store k-mer sequences
CREATE TABLE IF NOT EXISTS dna_sequences (
                                             id serial PRIMARY KEY,
                                             kmer_sequence kmer
);

-- Step 3: Create SP-GiST index on kmer_sequence
CREATE INDEX kmer_spgist_idx
    ON dna_sequences
        USING spgist (kmer_sequence kmer_spgist_ops);

-- Step 4: Insert kmers (of TYPE KMER) into the table
INSERT INTO dna_sequences (kmer_sequence)
VALUES ('ACGT'), ('ACGA'), ('ACGC'), ('ACGG'), 
         ('ACAT'), ('ACAA'), ('ACAC'), ('ACAG'),
         ('AGCT'), ('AGCA'), ('AGCC'), ('AGCG'),
         ('AGAT'), ('AGAA'), ('AGAC'), ('AGAG');


-- Step 5: Analyze the table to update statistics
ANALYZE dna_sequences;


-- Step 7: Verify the index creation with basic and complex queries
-- Step 7.1: Check equality search
SELECT 'Equality search using SP-GiST index';
EXPLAIN (ANALYZE, BUFFERS) SELECT * FROM dna_sequences WHERE kmer_sequence = 'ACGT';
SELECT * FROM dna_sequences WHERE kmer_sequence = 'ACGT';

-- Step 7.2: Check prefix search that forces deeper traversal
SELECT 'Prefix search using SP-GiST index';
EXPLAIN (ANALYZE, BUFFERS) SELECT * FROM dna_sequences WHERE kmer_sequence ^@ 'AC';
SELECT * FROM dna_sequences WHERE kmer_sequence ^@ 'AC';

-- Step 8: Cleanup the database after testing
DROP INDEX IF EXISTS kmer_spgist_idx;
DROP TABLE IF EXISTS dna_sequences;
DROP EXTENSION IF EXISTS dnaext;