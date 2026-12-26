// expect: ill-formed
// [basic.scope.scope]/4, /6: in a block, an anonymous union variable's member and a class of its name, in
// either order
int main() {
  union { int x; };
  struct x {};
  return 0;
}
