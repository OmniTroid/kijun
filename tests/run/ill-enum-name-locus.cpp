// expect: ill-formed
// [basic.scope.pdecl]/3: the locus of an enum-specifier is immediately after its enum-head, so in
// the enumerator-list `E` names the enumeration, which hides the variable E; an enumerator value
// must be an integral constant expression ([dcl.enum]/2).
const int E = 1;
int main() {
  enum E { a = E };
  return a;
}
