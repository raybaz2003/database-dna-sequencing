---- SETUP ----
CREATE
EXTENSION dnaext;

-- Create the dna_sequences and kmer_sequences tables
DROP TABLE IF EXISTS dna_sequences;
SELECT 'Creating dna_sequences table';
CREATE TABLE dna_sequences
(
    id      SERIAL PRIMARY KEY,
    dna_seq dna
);

SELECT 'Creating kmer_sequences table';
CREATE TABLE kmer_sequences
(
    id       SERIAL PRIMARY KEY,
    kmer_seq kmer
);

---- INSERT ----
-- Load the DNA sequences from the FASTQ files into the dna_sequences table
SELECT 'Loading data from SRR31642010_1.fastq';
SELECT load_fastq_data('SRR31642010_1.fastq', 10000, 'dna_sequences');

--- INDEX ANALYSIS ---
-- Create the SP-GiST index on the kmer_seq column in the kmer_sequences table
-- Disable bitmap and sequential scans to force index usage
SET
enable_bitmapscan = off;
SET
enable_seqscan = off;
CREATE INDEX kmer_spgist_idx
    ON kmer_sequences
    USING spgist (kmer_seq kmer_spgist_ops);

-- Insert kmers generated from the dna_sequences tuples into the kmer_sequences table
INSERT INTO kmer_sequences (kmer_seq)
SELECT generate_kmers(dna_seq, 32)
FROM dna_sequences;

-- Display the first 10 rows of the dna_sequences and kmer_sequences tables (for verification)
SELECT 'Displaying dna_sequences table';
SELECT *
FROM dna_sequences LIMIT 10;

SELECT 'Displaying kmer_sequences table';
SELECT *
FROM kmer_sequences LIMIT 10;

-- ========================
-- INDEX SCAN VS SEQ SCAN
-- ========================

-- Search for a kmer sequence in the kmer_sequences table and analyse the query for index usage
SELECT 'Searching for a kmer sequence (EQUALITY SEARCH - INDEX SCAN) in the kmer_sequences table';
SELECT *
FROM kmer_sequences
WHERE kmer_seq = 'GATCCGGCTAATAGAGACTTGAAAATGATGAG';
EXPLAIN
(ANALYZE, BUFFERS)
SELECT *
FROM kmer_sequences
WHERE kmer_seq = 'GATCCGGCTAATAGAGACTTGAAAATGATGAG';

-- Enable sequential scans for the same query to compare performance statistics
SET enable_seqscan = on;
SELECT 'Searching for a kmer sequence (EQUALITY SEARCH - SEQUENTIAL SCAN) in the kmer_sequences table';
EXPLAIN
(ANALYZE, BUFFERS)
SELECT *
FROM kmer_sequences
WHERE kmer_seq = 'GATCCGGCTAATAGAGACTTGAAAATGATGAG';
SET enable_seqscan = off;

-- Search for a prefix in the kmer_sequences table and analyse the query for index usage
SELECT 'Searching for a PREFIX (INDEX SCAN) in the kmer_sequences table';
SELECT *
FROM kmer_sequences
WHERE kmer_seq ^@ 'AATTACCG';
EXPLAIN
(ANALYZE, BUFFERS)
SELECT *
FROM kmer_sequences
WHERE kmer_seq ^@ 'AATTACCG';

SET enable_seqscan = on;
SELECT 'Searching for a PREFIX (SEQUENTIAL SCAN) in the kmer_sequences table';
EXPLAIN
(ANALYZE, BUFFERS)
SELECT *
FROM kmer_sequences
WHERE kmer_seq ^@ 'AATTACCG';
SET enable_seqscan = off;

----- KMER COUNTING SUPPORT -----
-- Count all 29-mers in the DNA sequence
SELECT 'Counting all 29-mers in the DNA sequence';
SELECT kmer, count(*)
FROM dna_sequences,
     generate_kmers(dna_seq, 29) AS k(kmer)
GROUP BY k.kmer
ORDER BY count(*) DESC;

-- Test the total, distinct, and unique count of 30-mers
SELECT 'Calculating total, distinct, and unique count of 30-mers';
-- This subquery generates the k-mers and counts them
WITH kmers AS (SELECT k.kmer, count(*)
               FROM dna_sequences,
                    generate_kmers(dna_seq, 30) AS k(kmer)
               GROUP BY k.kmer)

-- Then this query calculates the total, distinct, and unique counts
SELECT sum(count) AS total_count,
       count(*)   AS distinct_count,
       count(*)      FILTER (WHERE count = 1) AS unique_count
FROM kmers;

-- Test the hash function directly
SELECT 'Testing the hash function';
SELECT k.kmer, kmer_hash(k.kmer)
FROM dna_sequences,
     generate_kmers(dna_seq, 31) AS k(kmer)
GROUP BY k.kmer;
EXPLAIN
(ANALYZE, BUFFERS)
SELECT k.kmer, kmer_hash(k.kmer) -- To ensure hash index scan is used
FROM dna_sequences,
     generate_kmers(dna_seq, 31) AS k(kmer)
GROUP BY k.kmer;

-- Cleanup the database after testing
drop table
    if exists dna_sequences;
drop table
    if exists kmer_sequences;
DROP
EXTENSION dnaext CASCADE;