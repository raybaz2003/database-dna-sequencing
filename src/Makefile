EXTENSION = dnaext
MODULES = dnaext utils

# Add the real data extraction files with their relative paths
REAL_DATA_DIR = Real-Data
MODULES += $(REAL_DATA_DIR)/fastq_parser

# Add the additional SP-GiST source files with their relative paths
SPGIST_DIR = SP-GiST
MODULES += $(SPGIST_DIR)/kmer_choose $(SPGIST_DIR)/kmer_config $(SPGIST_DIR)/kmer_inner_consistent $(SPGIST_DIR)/kmer_leaf_consistent $(SPGIST_DIR)/kmer_picksplit $(SPGIST_DIR)/spgist_utils

# The data files required for PostgreSQL to recognize the extension
DATA = dnaext--1.0.sql dnaext.control

PG_CONFIG ?= pg_config
PGXS = $(shell $(PG_CONFIG) --pgxs)
include $(PGXS)

# Directory for PostgreSQL server headers
INCLUDE_SERVER = $(shell $(PG_CONFIG) --includedir-server)

# Object files for each module
OBJS = \
	dnaext.o utils.o\
	$(SPGIST_DIR)/kmer_choose.o $(SPGIST_DIR)/kmer_config.o $(SPGIST_DIR)/kmer_inner_consistent.o $(SPGIST_DIR)/kmer_leaf_consistent.o $(SPGIST_DIR)/kmer_picksplit.o $(SPGIST_DIR)/spgist_utils.o \
	$(REAL_DATA_DIR)/fastq_parser.o

# Rule to build the shared library (.so) for PostgreSQL
dnaext.so: $(OBJS)
	$(CC) -shared -o $@ $(OBJS) $(LDFLAGS)

# Pattern rule to compile .c files into .o files, adding the server include directory
$(SPGIST_DIR)/%.o: $(SPGIST_DIR)/%.c
	$(CC) $(CFLAGS) -I$(INCLUDE_SERVER) -c -o $@ $<

# Pattern rule to compile other .c files into .o files, adding the server include directory
%.o: %.c
	$(CC) $(CFLAGS) -I$(INCLUDE_SERVER) -I. -c -o $@ $<
