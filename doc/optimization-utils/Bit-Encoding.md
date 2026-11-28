## Bit encoding : Procedure

Example: Encoding the sequence `"ACGT"`.

### Iteration 1 (i = 0)

1. **Current nucleotide**: `sequence[0]` is `'A'`.
2. **Byte index**: `byte_index = 0`.
3. **Bit offset**: `bit_offset = 6`.

4. **Encode nucleotide**:
   - `encoded_nucleotide_int = encode_nucleotide('A') = 00`.


6. **Shift bits**:
   - `shifted_bits = two_bits << bit_offset = 0b00 << 6 = 0b00000000`.

7. **Mask**:
   - `mask = 0b00111111` (for `i % 4 == 0`).

8. **Clear bits**:
   - `dna->data[0] &= mask = dna->data[0] & 0b00111111`.

9. **Set bits**:
   - `dna->data[0] |= shifted_bits = dna->data[0] | 0b00000000`.

### Iteration 2 (i = 1)

1. **Current nucleotide**: `sequence[1]` is `'C'`.
2. **Byte index**: `byte_index = 0`.
3. **Bit offset**: `bit_offset = 4`.

4. **Encode nucleotide**:
   - `encoded_nucleotide_int = encode_nucleotide('C') = 01`.

6. **Shift bits**:
   - `shifted_bits = two_bits << bit_offset = 0b01 << 4 = 0b00010000`.

7. **Mask**:
   - `mask = 0b11001111` (for `i % 4 == 1`).

8. **Clear bits**:
   - `dna->data[0] &= mask = dna->data[0] & 0b11001111`.

9. **Set bits**:
   - `dna->data[0] |= shifted_bits = dna->data[0] | 0b00010000`.

### Iteration 3 (i = 2)

1. **Current nucleotide**: `sequence[2]` is `'G'`.
2. **Byte index**: `byte_index = 2 / 4 = 0`.
3. **Bit offset**: `bit_offset = 6 - (2 % 4) * 2 = 2`.

4. **Encode nucleotide**:
   - `encoded_nucleotide_int = encode_nucleotide('G') = 2`.

5. **Extract two bits**:
   - `two_bits = encoded_nucleotide_int & 0b11 = 2 & 0b11 = 0b10`.

6. **Shift bits**:
   - `shifted_bits = two_bits << bit_offset = 0b10 << 2 = 0b00001000`.

7. **Mask**:
   - `mask = 0b11110011` (for `i % 4 == 2`).

8. **Clear bits**:
   - `dna->data[0] &= mask = dna->data[0] & 0b11110011`.

9. **Set bits**:
   - `dna->data[0] |= shifted_bits = dna->data[0] | 0b00001000`.

### Iteration 4 (i = 3)

1. **Current nucleotide**: `sequence[3]` is `'T'`.
2. **Byte index**: `byte_index = 3 / 4 = 0`.
3. **Bit offset**: `bit_offset = 6 - (3 % 4) * 2 = 0`.

4. **Encode nucleotide**:
   - `encoded_nucleotide_int = encode_nucleotide('T') = 3`.

5. **Extract two bits**:
   - `two_bits = encoded_nucleotide_int & 0b11 = 3 & 0b11 = 0b11`.

6. **Shift bits**:
   - `shifted_bits = two_bits << bit_offset = 0b11 << 0 = 0b00000011`.

7. **Mask**:
   - `mask = 0b11111100` (for `i % 4 == 3`).

8. **Clear bits**:
   - `dna->data[0] &= mask = dna->data[0] & 0b11111100`.

9. **Set bits**:
   - `dna->data[0] |= shifted_bits = dna->data[0] | 0b00000011`.

### Summary

After processing the sequence `"ACGT"`, the `dna->data` array will contain the encoded nucleotides as follows:

- `dna->data[0]` will be `0b00011011`.

This process continues for each nucleotide in the sequence, encoding them into the `dna->data` array.


### Details
```c
dna -> data[byte_index] |= shifted_bits;
```
This is a bitwise OR operation.
