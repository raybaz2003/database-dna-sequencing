# dnaext — DNA sequence types for PostgreSQL

[![CI](https://github.com/raybaz2003/database-dna-sequencing/actions/workflows/ci.yml/badge.svg)](https://github.com/raybaz2003/database-dna-sequencing/actions/workflows/ci.yml)

A PostgreSQL extension, written in C, that makes DNA a first-class citizen of the database.
It adds compact data types for DNA sequences and k-mers, SQL functions to generate and count
k-mers, pattern matching with IUPAC ambiguity codes, a FASTQ file loader, and a custom
**SP-GiST index** for fast exact and prefix search on k-mers.

> **My role** (team project, Université libre de Bruxelles): I designed and implemented the data
> structures (2-bit packed storage for the `dna` and `kmer` types, 4-bit masks for `qkmer` patterns)
> and the SP-GiST index ([`src/SP-GiST/`](src/SP-GiST)) that makes exact and prefix search on
> k-mers fast.
>
> An AI assistant was used only afterwards, in November 2026, to translate the project to English,
> document it, add tests and CI, and fix a few bugs.

**Languages and technologies:** C (PostgreSQL server extension API: `fmgr`, varlena types,
SPI, SP-GiST access method) · SQL · Make (PGXS)

---

## Why

Storing DNA as plain `text` wastes space (1 byte per nucleotide) and makes biology-specific
queries awkward. `dnaext` stores each nucleotide in **2 bits** (4 nucleotides per byte), validates
input on insertion, and lets you do things like k-mer counting or pattern search directly in SQL,
with index support.

## Features

| Feature | What it does |
|---|---|
| `dna` type | A DNA sequence made of `A`, `C`, `G`, `T` (case-insensitive). Stored with 2 bits per nucleotide. Invalid characters are rejected on insert. |
| `kmer` type | A short sequence of at most **32** nucleotides, same 2-bit encoding. |
| `qkmer` type | A *query* k-mer that can contain [IUPAC ambiguity codes](https://www.bioinformatics.org/sms/iupac.html) (`N` = any base, `R` = A or G, `Y` = C or T, …). Stored with 4 bits per position, one bit per possible base. |
| `generate_kmers(dna, k)` | Set-returning function: returns every k-mer of the sequence (sliding window, step 1). |
| `length(x)` | Number of nucleotides in a `dna`, `kmer` or `qkmer` value. |
| `=` on `kmer` | Equality, usable in hash joins. |
| `^@` on `kmer` | "Starts with" (prefix match): `kmer ^@ 'ACG'`. |
| `@>` (`qkmer @> kmer`) | Does the pattern match the k-mer? e.g. `'ANGT' @> 'ACGT'` is true. |
| Hash support | `kmer` values can be used in `GROUP BY`, `DISTINCT` and hash indexes. |
| SP-GiST index (`kmer_spgist_ops`) | A radix-tree index on k-mers that speeds up `=` and `^@` queries. |
| `load_fastq_data(file, max_rows, table)` | Reads a FASTQ file (the standard format of sequencing machines) and inserts its reads into a table. Reads containing unknown bases (`N`) are skipped. |

## How it works (short version)

- **Bit encoding.** `A=00`, `C=01`, `G=10`, `T=11`. Four nucleotides are packed into each byte,
  and the nucleotide count is stored in a small header. A 12-nucleotide sequence therefore takes
  3 bytes of payload instead of 12. For `qkmer`, each position is a 4-bit mask (`A=0001`,
  `C=0010`, `G=0100`, `T=1000`), so an ambiguity code is simply the OR of the bases it allows
  (`N=1111`). Matching a pattern against a k-mer becomes a bitwise test.
- **SP-GiST index.** The five support functions (`config`, `choose`, `picksplit`,
  `inner_consistent`, `leaf_consistent`) implement a radix tree over k-mer prefixes, adapted from
  PostgreSQL's built-in radix tree for `text`. Each inner node splits on the next nucleotide, so an
  equality or prefix query only visits the matching branch of the tree.
- **FASTQ loading.** A small C parser reads FASTQ records (4 lines per read). The extension then
  inserts each sequence into your table through PostgreSQL's SPI interface.

Step-by-step notes on each part are in [`doc/`](doc).

## Results

Measured by [`test/benchmark/benchmark.sql`](test/benchmark/benchmark.sql) in CI (PostgreSQL 17 on a
GitHub Actions runner, random data, fixed seed). Timings are medians of 7 runs.

| Measurement | `text` / sequential scan | `dna` / `kmer` with SP-GiST |
|---|---|---|
| Storage, 100,000 reads of 150 bases | 154 bytes per value, 19 MB table | **44 bytes per value, 8.7 MB table** |
| Equality lookup in 1,000,000 random 12-mers | 26.1 ms | **0.02 ms** |
| Prefix lookup (6 bases) in the same table | 25.8 ms | **0.08 ms** |

The SP-GiST index on the 1,000,000 k-mers takes 34 MB. Counting all 21-mers of 10,000 reads
(1.3 million k-mers, `generate_kmers` + `GROUP BY`) takes 0.9 s.

## Repository structure

```
src/
├── dnaext.c             # SQL-callable functions: I/O for the 3 types, generate_kmers, operators, FASTQ loader
├── utils.c / utils.h    # Type layouts, validation, 2-bit and 4-bit encoding/decoding
├── SP-GiST/             # The 5 SP-GiST support functions + shared helpers
├── Real-Data/           # FASTQ parser
├── dnaext--1.0.sql      # SQL definitions: types, functions, operators, operator classes
├── dnaext.control       # Extension metadata
└── Makefile             # PGXS build
test/
├── regression/          # Self-checking regression suite (fails on the first wrong result)
├── benchmark/           # Storage and query-time benchmark
├── main-test-scripts/   # Example scripts for dna, kmer, qkmer and k-mer counting
├── spgist-test/         # Scripts that force and inspect SP-GiST index usage
└── genome-test/         # Real-data test: load a yeast genome sample and index its k-mers
doc/                     # Design notes: bit encoding, SP-GiST functions, real-data pipeline
```

## Installation

### Requirements

- **PostgreSQL 16 or 17** (both are built and tested in CI).
- The PostgreSQL **server development headers** and `pg_config`:
  - Debian/Ubuntu: `sudo apt install postgresql-17 postgresql-server-dev-17`
  - macOS (Homebrew): `brew install postgresql@17`
- `gcc` and `make`.

### Build and install

```bash
git clone https://github.com/raybaz2003/database-dna-sequencing.git
cd database-dna-sequencing/src
make
sudo make install
```

If several PostgreSQL versions are installed, point the build to the right one:

```bash
make PG_CONFIG=/usr/lib/postgresql/17/bin/pg_config
sudo make install PG_CONFIG=/usr/lib/postgresql/17/bin/pg_config
```

### Enable the extension in a database

```bash
createdb dnatest
psql -d dnatest -c "CREATE EXTENSION dnaext;"
```

## Usage examples

```sql
-- Store DNA sequences
CREATE TABLE reads (
    id      serial PRIMARY KEY,
    dna_seq dna
);
INSERT INTO reads (dna_seq) VALUES ('ACGTACGTACGT'), ('GTCAGTCA');

SELECT id, dna_seq, length(dna_seq) FROM reads;

-- All 3-mers of every read
SELECT r.id, k.kmer
FROM reads r, generate_kmers(r.dna_seq, 3) AS k(kmer);

-- K-mer counting: the most frequent 3-mers
SELECT k.kmer, count(*)
FROM reads r, generate_kmers(r.dna_seq, 3) AS k(kmer)
GROUP BY k.kmer
ORDER BY count(*) DESC;

-- Prefix search: k-mers starting with ACG
SELECT k.kmer
FROM reads r, generate_kmers(r.dna_seq, 4) AS k(kmer)
WHERE k.kmer ^@ 'ACG';

-- Pattern search with ambiguity codes (N = any base)
SELECT k.kmer
FROM reads r, generate_kmers(r.dna_seq, 4) AS k(kmer)
WHERE 'ANGT'::qkmer @> k.kmer;

-- Index k-mers for fast equality / prefix lookups
CREATE TABLE kmers (id serial PRIMARY KEY, kmer_seq kmer);
INSERT INTO kmers (kmer_seq)
SELECT generate_kmers(dna_seq, 8) FROM reads;
CREATE INDEX kmers_spgist_idx ON kmers USING spgist (kmer_seq kmer_spgist_ops);

SELECT * FROM kmers WHERE kmer_seq = 'ACGTACGT';
SELECT * FROM kmers WHERE kmer_seq ^@ 'GTCA';
```

## Working with real genomic data

The [`test/genome-test`](test/genome-test) scripts load real sequencing reads of baker's yeast
(*Saccharomyces cerevisiae*, NCBI SRA run [SRR31642010](https://www.ncbi.nlm.nih.gov/sra/SRR31642010)):

```bash
# 1. Download the reads with the NCBI SRA Toolkit (Debian/Ubuntu: sudo apt install sra-toolkit)
prefetch SRR31642010
fastq-dump SRR31642010          # produces SRR31642010_1.fastq

# 2. Make the file readable by the PostgreSQL server, then in psql:
```

```sql
CREATE TABLE dna_sequences (id serial PRIMARY KEY, dna_seq dna);
-- Load the first 10,000 reads (the table needs a column named dna_seq)
SELECT load_fastq_data('/absolute/path/to/SRR31642010_1.fastq', 10000, 'dna_sequences');
```

The full pipeline (download, parsing, loading, indexing 32-mers) is documented in
[`doc/real-data/`](doc/real-data) and scripted in
[`test/genome-test/real-data-extraction.sql`](test/genome-test/real-data-extraction.sql).

## Tests

[`test/regression/dnaext_regression.sql`](test/regression/dnaext_regression.sql) checks every type,
function and operator with assertions, including the error codes of invalid input, hash `GROUP BY`
and hash joins against a text-based reference, and SP-GiST answers against a sequential scan (and
that the index is actually used). It stops at the first failure:

```bash
psql -v ON_ERROR_STOP=1 -d dnatest -f test/regression/dnaext_regression.sql
psql -d dnatest -f test/benchmark/benchmark.sql        # the numbers in "Results"
```

GitHub Actions builds the extension and runs both on PostgreSQL 16 and 17 for every push, plus the
example scripts below, which print their results for manual inspection:

```bash
psql -d dnatest -f test/main-test-scripts/dnaext-test-script.sql
psql -d dnatest -f test/main-test-scripts/qkmer-test-script.sql
psql -d dnatest -f test/main-test-scripts/kmer_counting_test.sql
psql -d dnatest -f test/spgist-test/spgist-test-script.sql   # disables seq scans to force index usage
```

## Limitations

- `kmer` and `qkmer` hold at most 32 nucleotides (longer input is rejected).
- The nucleotide count is stored on 16 bits, so a `dna` value holds at most 65,535 nucleotides.
- Values are stored without compression or out-of-line storage (TOAST), so a row must fit in one
  8 kB page: a `dna` column holds about 30,000 nucleotides per row in practice. Store long genomes
  as several reads or fragments.
- `load_fastq_data` reads the file on the **database server**: the path must be readable by the
  PostgreSQL server process, and only superusers can call it by default.
- There is no B-tree operator class, so `ORDER BY kmer` is not supported (hashing is).
