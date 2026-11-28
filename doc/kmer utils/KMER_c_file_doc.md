# Kmer Function Explanations (Line by Line)

This document provides detailed explanations for each function in the `kmer.c` file. Each function is broken down line by line, including what the code is doing, why specific structures are used, and how the functionality is achieved.

## 1. **Input Function for K-mer Type (`kmer_in`)**

```c
PG_FUNCTION_INFO_V1(kmer_in);
Datum kmer_in(PG_FUNCTION_ARGS) {
    char *input_str = PG_GETARG_CSTRING(0);
    int input_len = strlen(input_str);

    // Validate the input length
    if (input_len > 32) {
        ereport(ERROR, (errmsg("k-mer length cannot exceed 32 nucleotides")));
    }

    // Check for invalid characters
    for (int i = 0; i < input_len; i++) {
        input_str[i] = toupper(input_str[i]);
        if (strchr("ACGT", input_str[i]) == NULL) {
            ereport(ERROR, (errmsg("invalid character in k-mer: %c", input_str[i])));
        }
    }

    // Allocate space for Kmer structure and set length
    Kmer *kmer = (Kmer *) palloc(VARHDRSZ + input_len);
    SET_VARSIZE(kmer, VARHDRSZ + input_len);

    // Copy input data to Kmer structure
    memcpy(kmer->data, input_str, input_len);

    PG_RETURN_POINTER(kmer);
}
```

### **Explanation**

- **`PG_FUNCTION_INFO_V1(kmer_in);`**:
  Registers the function as a PostgreSQL version 1 user-defined function. This macro makes the function accessible from SQL.

- **`Datum kmer_in(PG_FUNCTION_ARGS)`**:
  Defines the function named `kmer_in` that takes arguments provided by PostgreSQL. It returns a `Datum`, the fundamental PostgreSQL data type.

- **`char *input_str = PG_GETARG_CSTRING(0);`**:
  Retrieves the first argument passed to the function, which is a C string (`cstring`). This string represents the input k-mer.

- **Input Length Validation**:
  ```c
  if (input_len > 32) {
      ereport(ERROR, (errmsg("k-mer length cannot exceed 32 nucleotides")));
  }
  ```
  Checks if the input length exceeds 32. If it does, it throws an error. The reason for this constraint is that a k-mer should have a fixed length, and 32 is the maximum allowed length for this implementation.

- **Character Validation**:
  ```c
  for (int i = 0; i < input_len; i++) {
      input_str[i] = toupper(input_str[i]);
      if (strchr("ACGT", input_str[i]) == NULL) {
          ereport(ERROR, (errmsg("invalid character in k-mer: %c", input_str[i])));
      }
  }
  ```
  Iterates through each character of the input string to check if it is a valid nucleotide (A, C, G, T). It first converts each character to uppercase and then checks for validity. This ensures only standard bases are used.

- **Memory Allocation**:
  ```c
  Kmer *kmer = (Kmer *) palloc(VARHDRSZ + input_len);
  SET_VARSIZE(kmer, VARHDRSZ + input_len);
  ```
  Allocates memory for the `Kmer` structure using `palloc`, which is PostgreSQL's memory allocator. The `VARHDRSZ` accounts for the length header. `SET_VARSIZE` sets the size of the structure, combining the header size and the input length. his ensures that PostgreSQL knows how much memory is allocated to the Kmer structure, allowing the system to handle it properly during storage and retrieval.

- **Data Copy**:
  ```c
  memcpy(kmer->data, input_str, input_len);
  ```
  Copies the input string into the `data` field of the `Kmer` structure.

- **Return Statement**:
  ```c
  PG_RETURN_POINTER(kmer);
  ```
  Returns the pointer to the `Kmer` structure.

**Overall Functionality**: The `kmer_in` function takes a string as input, validates its length and characters, allocates memory, stores the data, and returns a k-mer type. This ensures that k-mers are stored in an efficient, standardized format.


## 2. **Output Function for K-mer Type (`kmer_out`)**

```c
PG_FUNCTION_INFO_V1(kmer_out);
Datum kmer_out(PG_FUNCTION_ARGS) {
    Kmer *kmer = (Kmer *) PG_GETARG_POINTER(0);
    int kmer_len = VARSIZE_ANY_EXHDR(kmer);  // Length without varlena header

    // Validate k-mer length
    if (kmer_len < 0) {
        ereport(ERROR, (errmsg("invalid k-mer length")));
    }

    // Convert Kmer data to a C string
    char *output_str = palloc(kmer_len + 1);
    memcpy(output_str, kmer->data, kmer_len);
    output_str[kmer_len] = '\0';

    PG_RETURN_CSTRING(output_str);
}
```

### **Explanation**

- **`Kmer *kmer = (Kmer *) PG_GETARG_POINTER(0);`**:
  Retrieves the first argument, which is a pointer to a `Kmer` structure.

- **Get Length**:
  ```c
  int kmer_len = VARSIZE_ANY_EXHDR(kmer);
  ```
  Gets the length of the `kmer` data, excluding the header (`VARHDRSZ`).

- **Validate Length**:
  ```c
  if (kmer_len < 0) {
      ereport(ERROR, (errmsg("invalid k-mer length")));
  }
  ```
  Ensures the k-mer length is valid.

- **Memory Allocation for Output String**:
  ```c
  char *output_str = palloc(kmer_len + 1);
  ```
  Allocates memory for the output string, ensuring enough space for a null terminator.

- **Copy Data**:
  ```c
  memcpy(output_str, kmer->data, kmer_len);
  output_str[kmer_len] = '\0';
  ```
  Copies the data from the `kmer` into the output string and appends a null terminator.

- **Return Statement**:
  ```c
  PG_RETURN_CSTRING(output_str);
  ```
  Returns the output string as a `cstring`.

**Overall Functionality**: The `kmer_out` function converts a `Kmer` structure back into a human-readable C string. This function is used when the `kmer` type needs to be output in SQL queries.


## 3. **K-mer Length Function (`kmer_length`)**

```c
PG_FUNCTION_INFO_V1(kmer_length);
Datum kmer_length(PG_FUNCTION_ARGS) {
    Kmer *kmer = (Kmer *) PG_GETARG_POINTER(0);

    // Validate Kmer Pointer
    if (kmer == NULL) {
        ereport(ERROR, (errmsg("null k-mer pointer")));
    }

    int32 len = VARSIZE_ANY_EXHDR(kmer);  // Get length excluding varlena header
    PG_RETURN_INT32(len);
}
```

### **Explanation**

- **Retrieve Kmer Pointer**:
  ```c
  Kmer *kmer = (Kmer *) PG_GETARG_POINTER(0);
  ```
  Gets the `kmer` structure from the input argument.

- **Pointer Validation**:
  ```c
  if (kmer == NULL) {
      ereport(ERROR, (errmsg("null k-mer pointer")));
  }
  ```
  Ensures the `kmer` pointer is not `NULL`.

- **Get Length**:
  ```c
  int32 len = VARSIZE_ANY_EXHDR(kmer);
  ```
  Retrieves the length of the `kmer` data, excluding the header.

- **Return Statement**:
  ```c
  PG_RETURN_INT32(len);
  ```
  Returns the length as an integer (`int32`).

**Overall Functionality**: This function returns the number of nucleotides in a `kmer`. It’s a utility function that provides basic information about a k-mer's size.


## 4. **Generate K-mers from a DNA Sequence (`generate_kmers`)**

```c
PG_FUNCTION_INFO_V1(generate_kmers);
Datum generate_kmers(PG_FUNCTION_ARGS) {
    FuncCallContext *funcctx;
    int32 position;

    if (SRF_IS_FIRSTCALL()) {
        // Initialize function call context
        funcctx = SRF_FIRSTCALL_INIT();

        // Get the input arguments
        text *dna_text = PG_GETARG_TEXT_P(0);
        int32 k = PG_GETARG_INT32(1);

        // Get the DNA sequence length
        int32 dna_len = VARSIZE_ANY_EXHDR(dna_text);

        // Validate the input length of k
        if (k <= 0) {
            ereport(ERROR, (errmsg("k must be greater than zero")));
        }
        if (k > dna_len) {
            ereport(ERROR, (errmsg("k cannot be greater than the DNA sequence length")));
        }
        if (k > 32) {
            ereport(ERROR, (errmsg("k-mer length cannot exceed 32 nucleotides")));
        }

        // Save the input data and parameters in the function context for reuse in SRF_PERCALL_SETUP
        funcctx->user_fctx = dna_text;
        funcctx->max_calls = dna_len - k + 1;  // Total number of k-mers
        funcctx->call_cntr = 0; // Initialize counter
    }

    funcctx = SRF_PERCALL_SETUP();

    // Extract values from function context
    position = funcctx->call_cntr;
    text *dna_text = (text *) funcctx->user_fctx;
    int32 k = PG_GETARG_INT32(1);
    int32 dna_len = VARSIZE_ANY_EXHDR(dna_text);

    // If we've generated all k-mers, we're done
    if (position + k > dna_len) {
        SRF_RETURN_DONE(funcctx);
    }

    // Allocate and fill a new Kmer structure for the current k-mer
    Kmer *kmer = (Kmer *) palloc(VARHDRSZ + k);
    SET_VARSIZE(kmer, VARHDRSZ + k);
    memcpy(kmer->data, VARDATA_ANY(dna_text) + position, k);

    // Wrap the Kmer in a Datum for returning
    SRF_RETURN_NEXT(funcctx, PointerGetDatum(kmer));
}
```

### **Explanation**

**WARNING** : since this function is complex, better read the `funcctx` doc [here](Funcctx_info.md)

- **Set Up Function Context** (for set-returning functions):
  ```c
  if (SRF_IS_FIRSTCALL()) {
      funcctx = SRF_FIRSTCALL_INIT();
  }
  ```
  This block initializes the function context during the first call. `SRF_IS_FIRSTCALL()` checks if this is the first time the function is called, while `SRF_FIRSTCALL_INIT()` prepares the function to return multiple rows. This ensures it sets up the environment correctly for generating multiple k-mers.

- **Retrieve Arguments**:
  ```c
  text *dna_text = PG_GETARG_TEXT_P(0);
  int32 k = PG_GETARG_INT32(1);
  ```
  Retrieves the DNA sequence (`text` type) and the k-mer length (`int32`).

- **Get DNA Length and Validate**:
  ```c
  int32 dna_len = VARSIZE_ANY_EXHDR(dna_text);
  if (k <= 0) {
      ereport(ERROR, (errmsg("k must be greater than zero")));
  }
  if (k > dna_len) {
      ereport(ERROR, (errmsg("k cannot be greater than the DNA sequence length")));
  }
  if (k > 32) {
      ereport(ERROR, (errmsg("k-mer length cannot exceed 32 nucleotides")));
  }
  ```
  Validates that `k` is appropriate for the given DNA length, is greater than zero, and does not exceed the 32-character limit.

- **Save Context Information**:
  ```c
  funcctx->user_fctx = dna_text;
  funcctx->max_calls = dna_len - k + 1;
  funcctx->call_cntr = 0;
  ```
  Saves the DNA sequence and other parameters in the function context for subsequent calls. `max_calls` is calculated to determine how many k-mers can be generated.

- **Per Call Setup**:
  ```c
  funcctx = SRF_PERCALL_SETUP();
  ```
  Sets up the context for each subsequent call to generate new rows.

- **Check Completion**:
  ```c
  if (position + k > dna_len) {
      SRF_RETURN_DONE(funcctx);
  }
  ```
  Determines if all k-mers have been generated; if yes, the function ends.

- **Allocate Kmer**:
  ```c
  Kmer *kmer = (Kmer *) palloc(VARHDRSZ + k);
  SET_VARSIZE(kmer, VARHDRSZ + k);
  memcpy(kmer->data, VARDATA_ANY(dna_text) + position, k);
  ```
  Allocates space for the k-mer, sets its size, and copies the appropriate segment from the DNA sequence.

- **Return Kmer**:
  ```c
  SRF_RETURN_NEXT(funcctx, PointerGetDatum(kmer));
  ```
  Returns the generated k-mer as a `Datum`.

**Overall Functionality**: This function generates all possible k-mers of length `k` from an input DNA sequence. It uses a set-returning function (SRF) mechanism, allowing the k-mers to be returned as multiple rows in SQL.

---