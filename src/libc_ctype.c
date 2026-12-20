#include <ctype.h>

/* Signatures match <ctype.h> exactly (int, not int32_t). All
 * predicates return 0 for EOF (-1) and any out-of-range value,
 * tolower/toupper return the argument unchanged in that case. */

int isdigit(int c) {
    return (c >= '0' && c <= '9');
}

int islower(int c) {
    return (c >= 'a' && c <= 'z');
}

int isupper(int c) {
    return (c >= 'A' && c <= 'Z');
}

int isalpha(int c) {
    return islower(c) || isupper(c);
}

int isalnum(int c) {
    return isalpha(c) || isdigit(c);
}

int isxdigit(int c) {
    return isdigit(c) ||
           (c >= 'a' && c <= 'f') ||
           (c >= 'A' && c <= 'F');
}

int isspace(int c) {
    return (c == ' ' || c == '\t' || c == '\n' ||
            c == '\r' || c == '\v' || c == '\f');
}

int isprint(int c) {
    return (c >= 0x20 && c <= 0x7E);
}

int iscntrl(int c) {
    return (c >= 0x00 && c <= 0x1F) || (c == 0x7F);
}

int ispunct(int c) {
    return isprint(c) && !isalnum(c) && !isspace(c);
}

int tolower(int c) {
    if (isupper(c)) {
        return c + ('a' - 'A');
    }
    return c;
}

int toupper(int c) {
    if (islower(c)) {
        return c - ('a' - 'A');
    }
    return c;
}
