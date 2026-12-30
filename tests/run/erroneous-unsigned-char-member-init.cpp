// expect: exit 0
// [basic.indet]/2: members and aggregate elements of unsigned char type initialized from an erroneous value
struct S { unsigned char m; int k; S(unsigned char c) : m(c), k(1) {} };
struct A { unsigned char a; int b; };
int main() { unsigned char c; S s(c); A x = { c, 3 }; A y{c, 3}; unsigned char arr[2] = { c, c }; (void)arr; (void)y;
  return s.k + x.b - 4; }
