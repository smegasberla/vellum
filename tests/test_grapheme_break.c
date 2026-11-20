#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern size_t vl_utf8_grapheme_next(const char *s, size_t len, size_t pos);

#define VL_TEST_LINE_CAP 4096u
#define VL_TEST_MAX_BOUNDARIES 1024u

static int append_utf8(char *out, size_t cap, size_t *length, uint32_t cp) {
    if (cp <= 0x7Fu) {
        if (*length + 1u > cap) return 0;
        out[(*length)++] = (char)cp;
    } else if (cp <= 0x7FFu) {
        if (*length + 2u > cap) return 0;
        out[(*length)++] = (char)(0xC0u | (cp >> 6));
        out[(*length)++] = (char)(0x80u | (cp & 0x3Fu));
    } else if (cp <= 0xFFFFu && !(cp >= 0xD800u && cp <= 0xDFFFu)) {
        if (*length + 3u > cap) return 0;
        out[(*length)++] = (char)(0xE0u | (cp >> 12));
        out[(*length)++] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
        out[(*length)++] = (char)(0x80u | (cp & 0x3Fu));
    } else if (cp <= 0x10FFFFu) {
        if (*length + 4u > cap) return 0;
        out[(*length)++] = (char)(0xF0u | (cp >> 18));
        out[(*length)++] = (char)(0x80u | ((cp >> 12) & 0x3Fu));
        out[(*length)++] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
        out[(*length)++] = (char)(0x80u | (cp & 0x3Fu));
    } else {
        return 0;
    }
    return 1;
}

static int is_break_marker(const char *token) {
    return strcmp(token, "\xC3\xB7") == 0;
}

static int is_no_break_marker(const char *token) {
    return strcmp(token, "\xC3\x97") == 0;
}

static int check_line(char *line, unsigned line_number, size_t *case_count,
                      size_t *boundary_count) {
    char text[VL_TEST_LINE_CAP];
    size_t expected[VL_TEST_MAX_BOUNDARIES];
    size_t text_len = 0, expected_count = 0;
    char *comment = strchr(line, '#');
    if (comment) *comment = '\0';

    char *token = strtok(line, " \t\r\n");
    if (!token) return 1;
    if (!is_break_marker(token)) {
        fprintf(stderr, "[FAIL] GraphemeBreakTest line %u: missing initial break marker\n", line_number);
        return 0;
    }

    for (;;) {
        token = strtok(NULL, " \t\r\n");
        if (!token) break;
        char *end = NULL;
        unsigned long cp = strtoul(token, &end, 16);
        if (end == token || *end != '\0' || cp > 0x10FFFFul ||
            !append_utf8(text, sizeof(text), &text_len, (uint32_t)cp)) {
            fprintf(stderr, "[FAIL] GraphemeBreakTest line %u: malformed codepoint token\n", line_number);
            return 0;
        }

        token = strtok(NULL, " \t\r\n");
        if (!token || (!is_break_marker(token) && !is_no_break_marker(token))) {
            fprintf(stderr, "[FAIL] GraphemeBreakTest line %u: missing boundary marker\n", line_number);
            return 0;
        }
        if (is_break_marker(token)) {
            if (expected_count >= VL_TEST_MAX_BOUNDARIES) {
                fprintf(stderr, "[FAIL] GraphemeBreakTest line %u: test vector is too long\n", line_number);
                return 0;
            }
            expected[expected_count++] = text_len;
        }
    }

    if (text_len == 0 || expected_count == 0 || expected[expected_count - 1u] != text_len) {
        fprintf(stderr, "[FAIL] GraphemeBreakTest line %u: incomplete test vector\n", line_number);
        return 0;
    }

    size_t pos = 0;
    for (size_t i = 0; i < expected_count; i++) {
        size_t actual = vl_utf8_grapheme_next(text, text_len, pos);
        (*boundary_count)++;
        if (actual != expected[i]) {
            fprintf(stderr,
                    "[FAIL] GraphemeBreakTest line %u: boundary %zu expected byte %zu, got %zu\n",
                    line_number, i, expected[i], actual);
            return 0;
        }
        pos = actual;
    }
    if (pos != text_len) {
        fprintf(stderr, "[FAIL] GraphemeBreakTest line %u: final byte offset mismatch\n", line_number);
        return 0;
    }
    (*case_count)++;
    return 1;
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "tests/data/GraphemeBreakTest-17.0.0.txt";
    FILE *file = fopen(path, "rb");
    if (!file) {
        fprintf(stderr, "[FAIL] cannot open Unicode grapheme fixture: %s\n", path);
        return 1;
    }

    char line[VL_TEST_LINE_CAP];
    unsigned line_number = 0;
    size_t cases = 0, boundaries = 0;
    int ok = 1;
    while (fgets(line, sizeof(line), file)) {
        line_number++;
        if (!check_line(line, line_number, &cases, &boundaries)) {
            ok = 0;
            break;
        }
    }
    if (ferror(file)) {
        fprintf(stderr, "[FAIL] error reading Unicode grapheme fixture\n");
        ok = 0;
    }
    fclose(file);

    if (!ok) return 1;
    printf("[PASS] Unicode 17.0 GraphemeBreakTest: %zu vectors, %zu boundaries\n",
           cases, boundaries);
    return 0;
}
