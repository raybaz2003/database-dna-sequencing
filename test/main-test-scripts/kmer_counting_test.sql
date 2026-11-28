Create extension if not exists dnaext;

-- Create a test DNA sequence table
CREATE TABLE test_dna_sequences (
    id serial PRIMARY KEY,
    sequence dna
);

-- Insert a sample DNA sequence
SELECT 'Inserting a sample DNA sequence';
INSERT INTO test_dna_sequences (sequence) VALUES ('ACGTACGT');
INSERT INTO test_dna_sequences (sequence) VALUES ('GTCAGTCA');

SELECT 'Displaying the test DNA sequences';
SELECT * FROM test_dna_sequences;

-- Test the k-mer generation and counting
-- Count all 3-mers in the DNA sequence
SELECT 'Counting all 3-mers in the DNA sequence';
SELECT k.kmer, count(*)
FROM test_dna_sequences, generate_kmers(sequence, 3) AS k(kmer)
GROUP BY k.kmer
ORDER BY count(*) DESC;

-- Test the total, distinct, and unique count of 3-mers
SELECT 'Calculating total, distinct, and unique count of 3-mers';
-- This subquery generates the k-mers and counts them
WITH kmers AS (
    SELECT k.kmer, count(*)
    FROM test_dna_sequences, generate_kmers(sequence, 3) AS k(kmer)
    GROUP BY k.kmer
)
-- Then this query calculates the total, distinct, and unique counts
SELECT sum(count) AS total_count,
       count(*) AS distinct_count,
       count(*) FILTER (WHERE count = 1) AS unique_count
FROM kmers;

-- Test the hash function directly
SELECT 'Testing the hash function';
SELECT k.kmer, kmer_hash(k.kmer)
FROM test_dna_sequences, generate_kmers(sequence, 3) AS k(kmer)
GROUP BY k.kmer;

-- Clean up
SELECT 'Dropping the test DNA sequence table';
DROP TABLE test_dna_sequences;
DRop extension if exists dnaext;