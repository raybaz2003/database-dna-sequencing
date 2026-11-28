-- Self-checking regression tests for the dnaext extension.
-- Every check raises an error when it fails, so the script stops at the first failure:
--
--   psql -v ON_ERROR_STOP=1 -d dnatest -f test/regression/dnaext_regression.sql
--
-- The script drops and re-creates the extension, so run it in a scratch database.

\set ON_ERROR_STOP on
\set VERBOSITY terse
SET client_min_messages = warning;

DROP EXTENSION IF EXISTS dnaext CASCADE;
CREATE EXTENSION dnaext;

-- expect_error(statement, sqlstate): fails unless the statement raises exactly that SQLSTATE.
CREATE FUNCTION pg_temp.expect_error(stmt text, expected_state text) RETURNS void AS $$
DECLARE
    raised boolean := false;
BEGIN
    BEGIN
        EXECUTE stmt;
    EXCEPTION WHEN OTHERS THEN
        raised := true;
        IF SQLSTATE <> expected_state THEN
            RAISE EXCEPTION 'expected SQLSTATE % but got % (%) for: %', expected_state, SQLSTATE, SQLERRM, stmt;
        END IF;
    END;
    IF NOT raised THEN
        RAISE EXCEPTION 'expected SQLSTATE % but the statement succeeded: %', expected_state, stmt;
    END IF;
END $$ LANGUAGE plpgsql;

-- Random sequence over an alphabet (the dummy argument forces one evaluation per row).
CREATE FUNCTION pg_temp.random_seq(n int, alphabet text, dummy int) RETURNS text AS $$
    SELECT string_agg(substr(alphabet, 1 + floor(random() * length(alphabet))::int, 1), '')
    FROM generate_series(1, n) WHERE dummy IS NOT NULL;
$$ LANGUAGE sql VOLATILE;

SELECT setseed(0.42);

------------------------------------------------------------------------------
-- dna
------------------------------------------------------------------------------
DO $$ BEGIN
    ASSERT 'ACGTACGTACGT'::dna::text = 'ACGTACGTACGT', 'dna: input/output round trip';
    ASSERT 'acgTa'::dna::text = 'ACGTA', 'dna: input is case-insensitive';
    ASSERT length('ACGTACGTACGTA'::dna) = 13, 'dna: length()';
    ASSERT length(repeat('ACGT', 16000)::dna) = 64000, 'dna: 64,000 nucleotides';
    ASSERT length(repeat('ACGT', 16000)::dna) = length(repeat('ACGT', 16000)::dna::text), 'dna: long round trip';
END $$;
SELECT pg_temp.expect_error($$SELECT 'ACGTX'::dna$$, '22P02');            -- invalid character
SELECT pg_temp.expect_error($$SELECT 'ACGN'::dna$$, '22P02');             -- N is not a DNA base
SELECT pg_temp.expect_error($$SELECT repeat('A', 65536)::dna$$, '22001'); -- longer than 65,535
-- Values are not TOASTed (storage = plain): a stored row must fit in one 8 kB page
CREATE TEMP TABLE long_dna (s dna);
INSERT INTO long_dna VALUES (repeat('ACGT', 7500)::dna);                                      -- 30,000 nt
SELECT pg_temp.expect_error($$INSERT INTO long_dna VALUES (repeat('ACGT', 10000)::dna)$$, '54000'); -- 40,000 nt

------------------------------------------------------------------------------
-- kmer
------------------------------------------------------------------------------
DO $$ BEGIN
    ASSERT 'ACGT'::kmer::text = 'ACGT', 'kmer: round trip';
    ASSERT 'acgt'::kmer::text = 'ACGT', 'kmer: input is case-insensitive';
    ASSERT length(repeat('T', 32)::kmer) = 32, 'kmer: 32 nucleotides accepted';
    ASSERT 'ACGT'::kmer = 'ACGT'::kmer, 'kmer: =';
    ASSERT NOT ('ACGT'::kmer = 'ACGA'::kmer), 'kmer: = different base';
    ASSERT NOT ('ACGT'::kmer = 'ACG'::kmer), 'kmer: = different length';
    ASSERT ('ACGT'::kmer = NULL::kmer) IS NULL, 'kmer: = is strict';
    ASSERT 'ACGTACGT'::kmer ^@ 'ACG'::kmer, 'kmer: ^@ prefix';
    ASSERT 'ACGTACGT'::kmer ^@ 'ACGTACGT'::kmer, 'kmer: ^@ whole k-mer';
    ASSERT NOT ('ACGTACGT'::kmer ^@ 'TGCA'::kmer), 'kmer: ^@ not a prefix';
    ASSERT NOT ('ACG'::kmer ^@ 'ACGT'::kmer), 'kmer: ^@ longer prefix';
END $$;
SELECT pg_temp.expect_error($$SELECT repeat('A', 33)::kmer$$, '22001');  -- longer than 32
SELECT pg_temp.expect_error($$SELECT 'ACGU'::kmer$$, '22P02');           -- invalid character

------------------------------------------------------------------------------
-- generate_kmers
------------------------------------------------------------------------------
DO $$ BEGIN
    ASSERT (SELECT count(*) FROM generate_kmers('ACGTACGTGCGT'::dna, 4)) = 9, 'generate_kmers: count';
    ASSERT (SELECT string_agg(k::text, ',' ORDER BY i)
            FROM generate_kmers('ACGTAC'::dna, 3) WITH ORDINALITY AS t(k, i)) = 'ACG,CGT,GTA,TAC',
           'generate_kmers: values and order';
    ASSERT (SELECT count(*) FROM generate_kmers(repeat('ACGT', 10)::dna, 32)) = 9, 'generate_kmers: k = 32';
END $$;
SELECT pg_temp.expect_error($$SELECT * FROM generate_kmers('ACGT'::dna, 0)$$, '22023');
SELECT pg_temp.expect_error($$SELECT * FROM generate_kmers('ACGT'::dna, 5)$$, '22023');
SELECT pg_temp.expect_error($$SELECT * FROM generate_kmers(repeat('A', 40)::dna, 33)$$, '22023');

------------------------------------------------------------------------------
-- k-mer counting: GROUP BY and joins use the hash operator class
------------------------------------------------------------------------------
CREATE TEMP TABLE reads (id int, seq dna);
INSERT INTO reads VALUES (1, 'ACGTACGT'), (2, 'ACGTTT');
-- read 1: ACGT CGTA GTAC TACG ACGT / read 2: ACGT CGTT GTTT
DO $$ BEGIN
    ASSERT (SELECT count(*) FROM (SELECT k FROM reads, generate_kmers(seq, 4) AS k GROUP BY k) g) = 6,
           'counting: distinct k-mers';
    ASSERT (SELECT c FROM (SELECT k, count(*) AS c FROM reads, generate_kmers(seq, 4) AS k GROUP BY k) g
            WHERE k = 'ACGT'::kmer) = 3, 'counting: occurrences of ACGT';
END $$;

CREATE TEMP TABLE random_kmers AS
    SELECT pg_temp.random_seq(1 + (g % 7), 'ACGT', g)::kmer AS k FROM generate_series(1, 20000) AS g;
ANALYZE random_kmers;
SET enable_sort = off;  -- force hash aggregation and hash joins
DO $$ BEGIN
    ASSERT (SELECT count(*) FROM (SELECT k FROM random_kmers GROUP BY k) a)
         = (SELECT count(DISTINCT k::text) FROM random_kmers), 'hash GROUP BY agrees with text';
    ASSERT (SELECT count(*) FROM random_kmers a JOIN random_kmers b ON a.k = b.k)
         = (SELECT count(*) FROM random_kmers a JOIN random_kmers b ON a.k::text = b.k::text), 'hash join agrees with text';
END $$;
RESET enable_sort;

------------------------------------------------------------------------------
-- qkmer (IUPAC patterns)
------------------------------------------------------------------------------
DO $$ BEGIN
    ASSERT 'rcgy'::qkmer::text = 'RCGY', 'qkmer: round trip, case-insensitive';
    ASSERT length('ANNT'::qkmer) = 4, 'qkmer: length()';
    ASSERT 'NNNN'::qkmer @> 'ACGT'::kmer, 'qkmer: N matches anything';
    ASSERT 'ACGT'::qkmer @> 'ACGT'::kmer, 'qkmer: exact';
    ASSERT 'RCGT'::qkmer @> 'GCGT'::kmer, 'qkmer: R = A or G';
    ASSERT NOT ('RCGT'::qkmer @> 'CCGT'::kmer), 'qkmer: R does not match C';
    ASSERT NOT ('YCGRACGT'::qkmer @> 'ACGTACGT'::kmer), 'qkmer: Y does not match A';
    ASSERT NOT ('ACG'::qkmer @> 'ACGT'::kmer), 'qkmer: different length';
    ASSERT contains('BDHV'::qkmer, 'CAAA'::kmer), 'qkmer: contains() = @>';
END $$;
SELECT pg_temp.expect_error($$SELECT 'ACGX'::qkmer$$, '22P02');
SELECT pg_temp.expect_error($$SELECT repeat('N', 33)::qkmer$$, '22001');

------------------------------------------------------------------------------
-- SP-GiST index: same answers as a sequential scan, and actually used
------------------------------------------------------------------------------
CREATE TEMP TABLE indexed AS
    SELECT pg_temp.random_seq(8 + (g % 9), 'ACGT', g)::kmer AS k FROM generate_series(1, 20000) AS g;
INSERT INTO indexed SELECT 'ACGTACGT'::kmer FROM generate_series(1, 25);
CREATE INDEX indexed_k_spgist ON indexed USING spgist (k);
ANALYZE indexed;

CREATE TEMP TABLE seq_answers AS
    SELECT (SELECT count(*) FROM indexed WHERE k = 'ACGTACGT'::kmer) AS eq,
           (SELECT count(*) FROM indexed WHERE k ^@ 'ACG'::kmer) AS prefix,
           (SELECT count(*) FROM indexed WHERE k ^@ 'TTTTTTTT'::kmer) AS prefix_long;

SET enable_seqscan = off;
DO $$
DECLARE
    plan text := '';
    line text;
BEGIN
    ASSERT (SELECT count(*) FROM indexed WHERE k = 'ACGTACGT'::kmer) = (SELECT eq FROM seq_answers), 'spgist: =';
    ASSERT (SELECT count(*) FROM indexed WHERE k ^@ 'ACG'::kmer) = (SELECT prefix FROM seq_answers), 'spgist: ^@';
    ASSERT (SELECT count(*) FROM indexed WHERE k ^@ 'TTTTTTTT'::kmer) = (SELECT prefix_long FROM seq_answers), 'spgist: ^@ long';
    ASSERT (SELECT eq FROM seq_answers) >= 25, 'spgist: test data';
    FOR line IN EXECUTE $q$EXPLAIN SELECT count(*) FROM indexed WHERE k ^@ 'ACG'::kmer$q$ LOOP
        plan := plan || line || E'\n';
    END LOOP;
    ASSERT plan LIKE '%indexed_k_spgist%', 'spgist: index not used: ' || plan;
END $$;
RESET enable_seqscan;

------------------------------------------------------------------------------
-- Privileges
------------------------------------------------------------------------------
DO $$ BEGIN
    ASSERT NOT has_function_privilege('public', 'load_fastq_data(text, int, text)', 'EXECUTE'),
           'load_fastq_data must not be executable by PUBLIC';
END $$;

\echo 'All dnaext regression tests passed.'
