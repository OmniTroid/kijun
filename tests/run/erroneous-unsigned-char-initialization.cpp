// expect: exit 0
// [basic.indet]/2's example `g`: an unsigned char object initialized from the erroneous value of an automatic unsigned char
// has that erroneous value, with no erroneous behavior (before S72, erroneous behavior)
int main() { unsigned char c; unsigned char d = c; static unsigned char s = d; (void)s; unsigned char* q = new unsigned char(d);
  delete q; return 0; }
