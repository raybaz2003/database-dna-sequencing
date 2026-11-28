# DNA SQL

## LANGUAGE
```sql
LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
```
- **C** : The function is written in C.
- **IMMUTABLE** : The function always returns the same result when given the same arguments. (the function does not modify the database)
- **STRICT** : The function always returns NULL when given NULL arguments.
- **PARALLEL SAFE** : The function can be executed in parallel.

## Data Type definition
```sql
CREATE TYPE dna (
    internallength = variable,
    input          = dna_in,
    output         = dna_out,
    receive        = dna_recv,
    send           = dna_send,
    alignment      = double
);
```
- **internallength** : The length of the data type is variable.
- **alignment** : The data type is aligned on 8-byte boundaries. This means that the data type is padded to a multiple of 8 bytes. Concretely in memory, the data type will be aligned on an address that is a multiple of 8.

<u>Question</u> : What should be the alignment of the `DNA` data type for optimal performance?

## Operators
```sql
CREATE OPERATOR == (
    PROCEDURE = dna_eq,
    LEFTARG  = dna,
    RIGHTARG = dna
);
```
<u> Questions </u> :
- **COMMUTATOR** : Should we define a commutator for the `==` operator?
- **NEGATOR** : Should we define a negator for the `==` operator?