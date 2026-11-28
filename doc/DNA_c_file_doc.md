# DNA.c
### usage of `static`
```c
static DNA *
dna_make(const char *seq)
//...
```
`static` : it means `dna_make` is only accessible in this file.

Why use `static` here?
- **Name conflict**: If foor example we have another file with another `dna_make` function, the linker will complain about the conflict. So, we use `static` to avoid this conflict.
- **Optimization**: The compiler can optimize the code better if it knows that the function is only used in this file.

### `palloc0(sizeof(DNA))`
- Provided by **PostgreSQL**.
- Allocates memory and <u>initializes it to **zero**</u>.
- Automatically **free** the memory when the memory context is destroyed (i.e when the query is done).

## `#include "fmgr.h"`
### `PG_FUNCTION_ARGS`
```c	
dna_out(PG_FUNCTION_ARGS)
{
  DNA *dna = PG_GETARG_DNA_P(0);
  //...
}
```
- **Encapsulation** : `PG_FUNCTION_ARGS` is a macro that encapsulates the arguments of the function call into a single argument.
- **Access** : It provides a way for the C function to access the arguments passed by PostgreSQL using `PG_GETARG_DNA_P(...)`.
### `PG_FUNCTION_INFO_V1`
```c
PG_FUNCTION_INFO_V1(dna_out);
Datum
dna_out(PG_FUNCTION_ARGS)
{
    //...
}
```
- **Purpose**: This macro registers the dna_out function with PostgreSQL's function manager.
- **Usage** : It is required for PostgreSQL to recognize the function and make it callable from SQL.

## `fmgr.h` defined macros
```c	
#define DatumGetDNAP(X)  ((DNA *) DatumGetPointer(X))
```
- **Purpose** : Converts a `Datum` to a pointer to a `DNA` structure.

```c
#define DNAPGetDatum(X)  PointerGetDatum(X)
```
- **Purpose** : Converts a pointer to a `DNA` structure to a `Datum`.

```c
#define PG_GETARG_DNA_P(n) DatumGetDNAP(PG_GETARG_DATUM(n))
```
- **Purpose** : Extracts the `n`th argument of the function call as a `Datum` and converts it to a pointer to a `DNA` structure.

```c
#define PG_RETURN_DNA_P(x) return DNAPGetDatum(x)
```
- **Purpose** : Converts a pointer to a `DNA` structure to a `Datum` and returns it.

## Other
### return `Datum`
```c
PG_FUNCTION_INFO_V1(dna_out);
Datum
dna_out(PG_FUNCTION_ARGS)
{
  //...
  char *result = dna_to_str(dna);
  //...
  PG_RETURN_CSTRING(result);
}
```
- `Datum` : standard return type for PostgreSQL functions
- `PG_RETURN_CSTRING(result)` : macro that converts C string to `Datum` and returns it.

### `PG_MODULE_MAGIC;`
- **Purpose**: Ensures version compatibility and safety when loading PostgreSQL extensions.
- **Usage**: It is required at the beginning of the file.

## Functions
### send and receive functions
`dna_rcv()`
- **Purpose** : Converts a binary representation of a DNA sequence received from the client into a DNA structure.

`dna_send()`
- **Purpose** : Converts a DNA structure into a binary representation to be sent to the client.

These functions enable the DNA data type to be efficiently transmitted between the client and the server in binary form, which is crucial for performance and interoperability.

### equality operator function
`dna_eq()`
- **Purpose** : Compares two DNA sequences for equality.
The comparison is made between two strings of DNA sequences
```c	
strcmp(a->sequence, b->sequence) == 0;
```

## Optimization
### `dna_eq()`
```c	
dna_eq_internal(DNA *a, DNA *b)
{
  return strcmp(a->sequence, b->sequence) == 0;
}
```
- It will probably be necessary to <u>optimize</u> this function <u>for large DNA sequences.</u> !!!

### `DNA` struct
```c
typedef struct
{
  int length;
  char *sequence;
} DNA;
```
It might be possible to optimize the `DNA` struct by using a more efficient representation (if there exists any).

### copy DNA sequence
```c
strcpy(dna->sequence, seq);
```
- **Optimization** : It might be possible to optimize the copying of the DNA sequence.

- Potential **Solution** : Use binary representation of DNA sequences instead of strings ?