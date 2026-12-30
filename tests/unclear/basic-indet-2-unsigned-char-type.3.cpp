// the run-time form: an indeterminate char initializing a char object. Clang 21.1.8 and GCC 16.2.0, -O0 and -O2, with and
// without -funsigned-char: exit 0; no binary can tell the readings apart (undefined behavior shows nothing here).
int main() { char* p = new char; char d = *p; (void)d; delete p; return 0; }
