// expect: exit 0
// [namespace.udecl]/10, [basic.scope.scope]/6: the block-scope declaration of ::f(int) and the
// declaration of ::f(int) named by `using ::f;` declare one entity, so they do not potentially conflict
int f(int x) { return x + 1; }
int main() {
  int f(int);
  using ::f;
  return f(1) == 2 ? 0 : 1;
}
