// expect: exit 0
// [class.copy.ctor]/16, [class.copy.assign]/13: the implicit copy of a union copies its object representation, indeterminate
// values included (before S72, a stop)
union V { int i; unsigned char c; };
int main() { V* p = new V; V w = *p; V x; x = *p; delete p; x.i = 3; return x.i - 3; }
