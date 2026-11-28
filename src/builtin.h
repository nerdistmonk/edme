#ifndef BUILTIN_H
#define BUILTIN_H

#include <stddef.h>

/* A file whose contents are compiled into the program. */
struct builtin_file {
	char *name;
	unsigned char *data;
	size_t size;
};

/* The default settings, read before any user rcfile. */
extern struct builtin_file builtin_defaults;

/* All syntax files, in the order they are registered. */
extern struct builtin_file builtin_syntaxes[];
extern const size_t builtin_syntax_count;

#endif /* BUILTIN_H */
