// [basic.indet]/2, [stmt.return]/2: does the return statement of a function returning unsigned char "initialize an object"?
// Clang 21.1.8, GCC 16.2.0 (-std=c++2c -pedantic-errors; pro.sh -O0, -O2, -fsanitize=address,undefined): exit 0.
// clang++ -fsanitize=memory: "WARNING: MemorySanitizer: use-of-uninitialized-value" (its eager checks of returned values,
// -fsanitize-memory-param-retval, on by default); with -fno-sanitize-memory-param-retval: no report.
unsigned char* p = new unsigned char;
unsigned char f() { return *p; }
unsigned char g() { unsigned char c = *p; return c; }
int main() { unsigned char d = f(); unsigned char e = g(); d = g(); (void)d; (void)e; delete p; return 0; }
