-- Storage and query-time benchmark for dnaext (random data, fixed seed).
--   psql -v ON_ERROR_STOP=1 -d dnatest -f test/benchmark/benchmark.sql
-- Results are printed as NOTICE lines. Timings depend on the machine.

\set ON_ERROR_STOP on
SET client_min_messages = notice;
CREATE EXTENSION IF NOT EXISTS dnaext;
SELECT setseed(0.1);

-- 32 random bases per md5 (hex digit -> base), concatenated to the requested length.
CREATE FUNCTION pg_temp.rand_bases(n int) RETURNS text AS $$
    SELECT substr(string_agg(translate(md5(random()::text), '0123456789abcdef', 'ACGTACGTACGTACGT'), ''), 1, n)
    FROM generate_series(1, (n + 31) / 32);
$$ LANGUAGE sql VOLATILE;

-- Median of 7 runs of a query, in milliseconds.
CREATE FUNCTION pg_temp.median_ms(q text) RETURNS numeric AS $$
DECLARE
    t timestamptz;
    times numeric[] := '{}';
BEGIN
    EXECUTE q;  -- warm-up
    FOR i IN 1..7 LOOP
        t := clock_timestamp();
        EXECUTE q;
        times := times || (extract(epoch FROM clock_timestamp() - t) * 1000)::numeric;
    END LOOP;
    RETURN (SELECT round(percentile_cont(0.5) WITHIN GROUP (ORDER BY x)::numeric, 2) FROM unnest(times) AS x);
END $$ LANGUAGE plpgsql;

-------------------------------------------------------------------------------
-- 1. Storage: 100,000 reads of 150 bases, dna vs text
-------------------------------------------------------------------------------
CREATE TABLE bench_reads_text AS SELECT g AS id, pg_temp.rand_bases(150) AS seq FROM generate_series(1, 100000) AS g;
CREATE TABLE bench_reads_dna AS SELECT id, seq::dna AS seq FROM bench_reads_text;
VACUUM ANALYZE bench_reads_text;
VACUUM ANALYZE bench_reads_dna;

DO $$ BEGIN
    RAISE NOTICE 'BENCH storage | text: % bytes/value, table % | dna: % bytes/value, table %',
        (SELECT round(avg(pg_column_size(seq)), 1) FROM bench_reads_text),
        pg_size_pretty(pg_total_relation_size('bench_reads_text')),
        (SELECT round(avg(pg_column_size(seq)), 1) FROM bench_reads_dna),
        pg_size_pretty(pg_total_relation_size('bench_reads_dna'));
END $$;

-------------------------------------------------------------------------------
-- 2. k-mer counting: all 21-mers of 10,000 reads (1.3 million k-mers)
-------------------------------------------------------------------------------
DO $$
DECLARE
    distinct_kmers bigint;
BEGIN
    SELECT count(*) INTO distinct_kmers FROM (
        SELECT k FROM bench_reads_dna, generate_kmers(seq, 21) AS k WHERE id <= 10000 GROUP BY k) s;
    RAISE NOTICE 'BENCH counting | 21-mers of 10,000 reads: % distinct, median % ms',
        distinct_kmers,
        pg_temp.median_ms($q$SELECT count(*) FROM (SELECT k, count(*) FROM bench_reads_dna, generate_kmers(seq, 21) AS k WHERE id <= 10000 GROUP BY k) s$q$);
END $$;

-------------------------------------------------------------------------------
-- 3. SP-GiST index vs sequential scan: 1,000,000 random 12-mers
-------------------------------------------------------------------------------
CREATE TABLE bench_kmers AS SELECT pg_temp.rand_bases(12)::kmer AS k FROM generate_series(1, 1000000);
CREATE INDEX bench_kmers_spgist ON bench_kmers USING spgist (k);
VACUUM ANALYZE bench_kmers;

DO $$
DECLARE
    eq_seq numeric; eq_idx numeric; pre_seq numeric; pre_idx numeric;
    eq_q text := $q$SELECT count(*) FROM bench_kmers WHERE k = 'ACGTACGTACGT'::kmer$q$;
    pre_q text := $q$SELECT count(*) FROM bench_kmers WHERE k ^@ 'ACGTAC'::kmer$q$;
BEGIN
    SET LOCAL enable_indexscan = off; SET LOCAL enable_bitmapscan = off; SET LOCAL enable_indexonlyscan = off;
    eq_seq := pg_temp.median_ms(eq_q); pre_seq := pg_temp.median_ms(pre_q);
    SET LOCAL enable_indexscan = on; SET LOCAL enable_bitmapscan = on; SET LOCAL enable_indexonlyscan = on;
    SET LOCAL enable_seqscan = off;
    eq_idx := pg_temp.median_ms(eq_q); pre_idx := pg_temp.median_ms(pre_q);
    RAISE NOTICE 'BENCH index | index size % | equality: seq % ms, spgist % ms | prefix (6 bases): seq % ms, spgist % ms',
        pg_size_pretty(pg_relation_size('bench_kmers_spgist')), eq_seq, eq_idx, pre_seq, pre_idx;
END $$;

DROP TABLE bench_reads_text, bench_reads_dna, bench_kmers;
