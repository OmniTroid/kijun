// expect: exit 0
// [basic.indet]/2: the second or third operand of a conditional whose result is of unsigned char type ([expr.cond]/5 for two
// lvalues, /7.1 for a prvalue) carries the indeterminate value to the initialization or assignment
int one = 1;
int main() { bool b = one == 1; unsigned char* p = new unsigned char; unsigned char e = 2;
  unsigned char d = b ? *p : e; unsigned char f = b ? *p : (unsigned char)1; d = !b ? e : *p; (void)d; (void)f; delete p; return 0; }
