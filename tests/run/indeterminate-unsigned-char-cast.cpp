// expect: exit 0
// [basic.indet]/2: the operand of a cast to unsigned char (static_cast, C-style, functional, braced functional) carries the
// indeterminate value
using U = unsigned char;
int main() { unsigned char* p = new unsigned char; unsigned char d = (unsigned char)*p; unsigned char e = static_cast<unsigned char>(*p);
  unsigned char f = U(*p); unsigned char g = U{*p}; d = (U)e; (void)d; (void)f; (void)g; delete p; return 0; }
