// expect: exit 0
// [basic.indet]/2: a discarded-value expression of unsigned char type ([expr.context]/2: a prvalue; an lvalue is not
// converted) may produce an indeterminate value
int one = 1;
unsigned char* p = new unsigned char;
unsigned char f() { return *p; }
int main() { bool b = one == 1; (unsigned char)*p; static_cast<unsigned char>(*p); b ? *p : (unsigned char)1; (0, (unsigned char)*p);
  f(); (void)f(); delete p; return 0; }
