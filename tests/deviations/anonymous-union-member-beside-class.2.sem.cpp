// expect: ill-formed
// [basic.scope.scope]/4, /6: the same in the other order
struct S { struct x {}; union { int x; }; };
int main() { return 0; }
