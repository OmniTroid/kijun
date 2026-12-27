// expect: ill-formed
// [dcl.inline]/1: inline on a block scope declaration, after a type name
struct S { int a; };
int main() {
  S inline s{1};
  return s.a;
}
