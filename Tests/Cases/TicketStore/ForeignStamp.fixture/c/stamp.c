#include <stdint.h>

typedef struct { uint64_t code; } Record;
typedef struct { Record record; } Envelope;

void overwrite(Record *value) { value->code = UINT64_C(4294967298); }
void overwrite_nested(Envelope *value) { overwrite(&value->record); }
