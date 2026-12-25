// expect: exit 8
// [basic.scope.hiding]/1, [dcl.enum]/12: an enumerator of an unscoped enumeration in a block hides a
// typedef-name, so `T * 2` is a multiplication
typedef int T;
int main() {
  enum { T = 4 };
  return T * 2;
}
