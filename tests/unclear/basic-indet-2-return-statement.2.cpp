// the same with an erroneous value (automatic storage): exit 0 with both compilers; MemorySanitizer as probe 1.
unsigned char g() { unsigned char c; return c; }
int main() { unsigned char d = g(); d = g(); (void)d; return 0; }
