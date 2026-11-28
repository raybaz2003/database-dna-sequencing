# Technical Summary of the Steps Taken To Achieve Real-World Genomic Data Integration

## 1. 🔍 Identifying Real-World Genomic Data

We started by selecting a real genomic dataset from the NCBI SRA database. After searching for *Saccharomyces
cerevisiae* (common choice), we chose a specific run (`SRR31642010`) to download and process. This choice ensured we
would have a realistic dataset to test our DNA database extension. You can find the
dataset [here](https://www.ncbi.nlm.nih.gov/sra/SRR31642010).

**Key Tasks**:

- Navigated the NCBI SRA website.
- Selected an appropriate dataset with manageable size (~ 1.2 Gbases / 330 Mb) and complexity.

## 2. 📥 Downloading and Preparing the Data

After identifying `SRR31642010`, we used the SRA Toolkit (installed using `sudo apt-get install sra-toolkit` command for
Linux) to download the `.sra` file and convert it into FASTQ format. The FASTQ files contain the raw reads (DNA
sequences) and their associated quality scores, which form the basis for subsequent parsing and database insertion.

**Key Tasks**:

- Used `prefetch` and `fastq-dump` commands from the SRA Toolkit.
- Generated `SRR31642010_1.fastq` and `SRR31642010_2.fastq` files for testing.

More specifically, the command sequence was the following (sequentially):

```bash
prefetch SRR31642010
fastq-dump SRR31642010
```

## 3. 🛠️ Parsing the FASTQ Data in C

We created a `fastq_parser.c` and `fastq_parser.h` pair to handle reading from FASTQ files. The parser:

- Reads each FASTQ record (4 lines per read).
- Extracts the read ID, nucleotide sequence, and quality string.
- Validates the format and returns a struct holding the parsed read data.

**Key Highlights**:

- Implemented a `FastqRead` **struct** to store read information.
- Created `parse_fastq_read()` function to return one `FastqRead` at a time.
- Ensured memory allocation and error handling were properly managed.

## 4. 🗄️ Integrating Parsing with the DNA Database Extension

With the parser working, we integrated it into our PostgreSQL extension. The goal was to:

- Use the parsed FASTQ reads as input.
- Insert these reads into a `dna_sequences` table in the database.
- Store sequences in a specialized `dna` data type and then query them using SQL.

**P.S.** _The dna sequences containing unknown bases ('N') were skipped during insertion.
In real genomic data, 'N' represents an unknown base, and handling it is crucial for data integrity._

**Key Steps**:

- Defined the `dna_sequences` table in `real-data-extraction.sql` test script.
- In `dnaext.c`, wrote a function `load_fastq_data(text)` that:
    - Uses Postgres SPI (Server Programming Interface) to connect and run SQL `INSERT` statements.
    - Calls `parse_fastq_read()` repeatedly to fetch reads.
    - Inserts each valid read into the `dna_sequences` table.
    - Skips reads containing unknown bases ('N').
    - Utilizes custom `dna` data type functions to properly store and handle DNA sequences.

## 5. 🧪 Testing and Querying the Integrated Setup

After implementing `load_fastq_data`, we conducted a series of tests to confirm that the integration from parsing to
database insertion and querying worked as intended.

**Initial Considerations**:

- **File Location Note**: PostgreSQL by default searches for external files in its data directory (
  e.g., `/var/lib/postgresql/17/main`). Before running `load_fastq_data('/path/to/file.fastq')`, we had to manually copy
  the FASTQ file into this directory so that Postgres could access it.

**Testing Procedure**:

1. **Running `load_fastq_data`**:  
   We invoked:
   ```sql
   SELECT load_fastq_data('/var/lib/postgresql/17/main/SRR31642010_1.fastq');
   ```
   This successfully parsed the reads and inserted them into the `dna_sequences` table.

2. **Facing Performance & Stability Issues**:  
   When attempting to load the entire dataset (over 4 million entries), the PostgreSQL server occasionally shut down
   abruptly. This suggested that inserting too many entries at once might be overwhelming the system.

3. **Introducing a Limiting Parameter**:  
   To mitigate these stability issues, we modified `load_fastq_data` to accept a `maximum_insertions` parameter,
   effectively capping the number of FASTQ records inserted:
   ```sql
   SELECT load_fastq_data('/var/lib/postgresql/17/main/SRR31642010_1.fastq', 100000); 
   ```
   Limiting insertions to a smaller subset (e.g., 100,000) allowed the process to complete smoothly without causing the
   server to crash.

**Verification Steps**:

- **Data Inspection**:
  ```sql
  SELECT * FROM dna_sequences LIMIT 10;
  ```
  This query confirmed that the expected sequences were inserted into the table.

- **Query Testing**:  
  By running various SQL queries that leveraged the `dna` data type (such as filtering by certain substrings, kmers or
  lengths), we confirmed that the data was correctly stored and queryable (check the following
  file : `real-data-extraction.sql` in the `test/genome-test` directory).

In essence, we adopted a careful, iterative testing approach—first ensuring the file could be read by Postgres, then
inserting sequences and verifying their presence, and finally controlling the insertion volume to maintain system
stability.

---

**To sum it all up**:

1. **Data Acquisition**: Identified and downloaded real genomic data from NCBI SRA.
2. **Preprocessing**: Converted `.sra` to `.fastq` files.
3. **Parsing**: Wrote a C-based FASTQ parser (`fastq_parser.c/h`).
4. **Database Integration**: Connected the parser to a PostgreSQL extension using SPI, inserting parsed reads into a
   custom table.
5. **Testing and Queries**: Validated the end-to-end workflow by running SQL queries on the loaded genomic data.