#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include "hotel.h"

/*
 * read_line - Reads a line of text safely using fgets.
 *
 * fgets(buf, size, stdin) reads at most size-1 characters and always
 * null-terminates, so it can never overflow the buffer.
 *
 * Returns:
 *   1  - line read, trailing newline stripped
 *   0  - EOF or read error
 *  -1  - line too long for buffer (remaining characters discarded)
 */
int read_line(char *buf, size_t size) {
    if (fgets(buf, (int)size, stdin) == NULL) {
        return 0;   /* EOF or read error */
    }

    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
        len--;
    }
    /* Strip carriage return (Windows CRLF line endings) */
    if (len > 0 && buf[len - 1] == '\r') {
        buf[len - 1] = '\0';
    }
    if (len == size - 1 && buf[len - 1] != '\n') {
        /* Line too long for buffer: discard the rest of the line. */
        int c;
        while ((c = getchar()) != '\n' && c != EOF) {
            /* discard */
        }
        return -1;   /* Too long */
    }

    return 1;   /* Line fit in buffer */
}

/*
 * read_int - Reads and validates an integer using fgets + strtol.
 *
 * Prints prompt, reads a line, parses with strtol, validates range.
 * On invalid input, reprompts automatically. Returns 0 only on EOF.
 */
int read_int(const char *prompt, int min, int max, int *out) {
    char buf[64];
    char *ptr;
    char *endptr;
    long value;

    while (1) {
        printf("%s", prompt);

        int result = read_line(buf, sizeof(buf));
        if (result == 0) {
            return 0;   /* EOF */
        }
        if (result == -1) {
            printf("Input too long. Please try again.\n");
            continue;
        }

        /* Skip leading whitespace */
        ptr = buf;
        while (*ptr == ' ' || *ptr == '\t') {
            ptr++;
        }
        if (*ptr == '\0') {
            printf("Empty input. Please enter a number.\n");
            continue;
        }

        errno = 0;
        value = strtol(ptr, &endptr, 10);

        /* No digits were converted */
        if (endptr == ptr) {
            printf("Invalid input. Please enter a number.\n");
            continue;
        }

        /* Reject trailing characters after the number (e.g. "12abc") */
        while (*endptr == ' ' || *endptr == '\t') {
            endptr++;
        }
        if (*endptr != '\0') {
            printf("Invalid input. Extra characters after number.\n");
            continue;
        }

        /* Range check: errno == ERANGE means strtol overflowed */
        if (errno == ERANGE) {
            printf("Number out of range. Please try again.\n");
            continue;
        }

        if (value < min || value > max) {
            printf("Value out of range [%d, %d]. Please try again.\n", min, max);
            continue;
        }

        *out = (int)value;
        return 1;
    }
}
