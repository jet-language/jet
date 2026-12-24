/* A recursive-descent JSON reader into a tree of nodes: the C standard library has none. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum { T_NULL, T_BOOL, T_INT, T_FLOAT, T_TEXT, T_ARRAY, T_OBJECT } Kind;

typedef struct Value Value;
typedef struct { char *bytes; size_t len; } Text;
struct Value {
    Kind kind;
    size_t len;
    union { bool yes; long long whole; double real; char *text; Value *items; } as;
    Text *keys;
};

static const char *at, *end;

static void fail(void) { fputs("not JSON\n", stderr); exit(1); }
static void *need(void *block) { if (!block) { fputs("no memory\n", stderr); exit(1); } return block; }
static void space(void) { while (at < end && (*at == ' ' || *at == '\n' || *at == '\r' || *at == '\t')) at++; }

static unsigned hex4(void) {
    if (end - at < 4) fail();
    unsigned value = 0;
    for (int i = 0; i < 4; i++) {
        char c = *at++;
        if (c >= '0' && c <= '9') value = value * 16 + (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f') value = value * 16 + (unsigned)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') value = value * 16 + (unsigned)(c - 'A' + 10);
        else fail();
    }
    return value;
}

static Text text(void) {
    if (at >= end || *at != '"') fail();
    const char *from = ++at;
    while (at < end && *at != '"') {
        if ((unsigned char)*at < 0x20) fail();
        at += *at == '\\' ? 2 : 1;
    }
    if (at >= end) fail();
    const char *stop = at;
    char *bytes = need(malloc((size_t)(stop - from) + 1));
    size_t len = 0;
    at = from;
    while (at < stop) {
        char c = *at++;
        if (c != '\\') { bytes[len++] = c; continue; }
        switch (*at++) {
            case '"': bytes[len++] = '"'; break;
            case '\\': bytes[len++] = '\\'; break;
            case '/': bytes[len++] = '/'; break;
            case 'b': bytes[len++] = '\b'; break;
            case 'f': bytes[len++] = '\f'; break;
            case 'n': bytes[len++] = '\n'; break;
            case 'r': bytes[len++] = '\r'; break;
            case 't': bytes[len++] = '\t'; break;
            case 'u': {
                unsigned cp = hex4();
                if (cp >= 0xDC00 && cp < 0xE000) fail();
                if (cp >= 0xD800 && cp < 0xDC00) {
                    if (end - at < 6 || at[0] != '\\' || at[1] != 'u') fail();
                    at += 2;
                    unsigned low = hex4();
                    if (low < 0xDC00 || low > 0xDFFF) fail();
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                }
                if (cp < 0x80) bytes[len++] = (char)cp;
                else if (cp < 0x800) { bytes[len++] = (char)(0xC0 | cp >> 6); bytes[len++] = (char)(0x80 | (cp & 63)); }
                else if (cp < 0x10000) { bytes[len++] = (char)(0xE0 | cp >> 12); bytes[len++] = (char)(0x80 | (cp >> 6 & 63)); bytes[len++] = (char)(0x80 | (cp & 63)); }
                else { bytes[len++] = (char)(0xF0 | cp >> 18); bytes[len++] = (char)(0x80 | (cp >> 12 & 63)); bytes[len++] = (char)(0x80 | (cp >> 6 & 63)); bytes[len++] = (char)(0x80 | (cp & 63)); }
                break;
            }
            default: fail();
        }
    }
    bytes[len] = 0;
    at = stop + 1;
    return (Text){bytes, len};
}

static bool digit(void) { return at < end && *at >= '0' && *at <= '9'; }

static Value number(void) {
    const char *from = at;
    bool whole = true;
    if (*at == '-') at++;
    if (!digit()) fail();
    if (*at == '0') at++; else while (digit()) at++;
    if (at < end && *at == '.') { whole = false; at++; if (!digit()) fail(); while (digit()) at++; }
    if (at < end && (*at == 'e' || *at == 'E')) {
        whole = false; at++;
        if (at < end && (*at == '+' || *at == '-')) at++;
        if (!digit()) fail();
        while (digit()) at++;
    }
    Value value = {.kind = whole ? T_INT : T_FLOAT};
    if (whole) value.as.whole = strtoll(from, NULL, 10); else value.as.real = strtod(from, NULL);
    return value;
}

static void word(const char *spelling) {
    size_t len = strlen(spelling);
    if ((size_t)(end - at) < len || memcmp(at, spelling, len)) fail();
    at += len;
}

static Value parse(int depth) {
    if (depth > 256) fail();
    space();
    if (at >= end) fail();
    Value value = {0};
    switch (*at) {
        case '"': { Text t = text(); value.kind = T_TEXT; value.as.text = t.bytes; value.len = t.len; return value; }
        case 't': word("true"); value.kind = T_BOOL; value.as.yes = true; return value;
        case 'f': word("false"); value.kind = T_BOOL; return value;
        case 'n': word("null"); return value;
        case '[': case '{': break;
        default: return number();
    }
    bool object = *at++ == '{';
    char close = object ? '}' : ']';
    size_t room = 0;
    value.kind = object ? T_OBJECT : T_ARRAY;
    space();
    if (at < end && *at == close) { at++; return value; }
    for (;;) {
        if (value.len == room) {
            room = room ? room * 2 : 4;
            value.as.items = need(realloc(value.as.items, room * sizeof(Value)));
            if (object) value.keys = need(realloc(value.keys, room * sizeof(Text)));
        }
        if (object) {
            space();
            Text key = text();
            for (size_t i = 0; i < value.len; i++)
                if (value.keys[i].len == key.len && !memcmp(value.keys[i].bytes, key.bytes, key.len)) fail();
            value.keys[value.len] = key;
            space();
            if (at >= end || *at++ != ':') fail();
        }
        value.as.items[value.len++] = parse(depth + 1);
        space();
        if (at >= end) fail();
        char c = *at++;
        if (c == close) return value;
        if (c != ',') fail();
    }
}

static void drop(Value *value) {
    if (value->kind == T_TEXT) free(value->as.text);
    if (value->kind != T_ARRAY && value->kind != T_OBJECT) return;
    for (size_t i = 0; i < value->len; i++) {
        if (value->keys) free(value->keys[i].bytes);
        drop(&value->as.items[i]);
    }
    free(value->as.items);
    free(value->keys);
}

static const Value *field(const Value *record, const char *name) {
    for (size_t i = 0; i < record->len; i++) if (!strcmp(record->keys[i].bytes, name)) return &record->as.items[i];
    fail();
    return NULL;
}

int main(int argc, char **argv) {
    FILE *input = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!input || fseek(input, 0, SEEK_END)) return 2;
    long size = ftell(input);
    rewind(input);
    char *source = need(malloc((size_t)size + 1));
    if (fread(source, 1, (size_t)size, input) != (size_t)size) return 2;
    source[size] = 0;
    fclose(input);
    long long score = 0;
    size_t records = 0, passed = 0, city_bytes = 0;
    for (int round = 1; round <= 20; round++) {
        at = source;
        end = source + size;
        Value tree = parse(0);
        space();
        if (at != end || tree.kind != T_ARRAY) fail();
        records += tree.len;
        if (round == 20) {
            for (size_t i = 0; i < tree.len; i++) {
                const Value *item = &tree.as.items[i];
                score += field(item, "score")->as.whole;
                passed += field(item, "ok")->as.yes;
                city_bytes += field(item, "city")->len;
            }
        }
        drop(&tree);
    }
    printf("records %zu score %lld passed %zu city_bytes %zu\n", records, score, passed, city_bytes);
    free(source);
    return 0;
}
