// expect: exit 1
// [dcl.meaning.general]/3, /8 (S93): `int (h());` at block scope declares the function h
int main() { int (h()); return h(); }
int h() { return 1; }
