// expect: exit 23
// [basic.scope.pdecl]/3, [basic.lookup.unqual]: a class defined in a block after a use of a
// namespace-scope variable of the same name hides it from its point of declaration on
int S = 2;
int main() {
  int a = S;
  struct S { int v = 3; };
  S s;
  return a * 10 + s.v;
}
