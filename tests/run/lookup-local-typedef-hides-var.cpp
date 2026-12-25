// expect: exit 8
// [basic.scope.hiding]/1: a block-scope typedef-name hides a variable of namespace scope, so
// `T * p` declares a pointer
int T = 3;
int main() {
  int x = 4;
  typedef int T;
  T * p = &x;
  return *p + sizeof(T);
}
