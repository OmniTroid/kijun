// expect: ill-formed
// [basic.scope.scope]/6: an anonymous union variable's member named as another variable of the block
int main() { int a = 0; union { int a; float f; }; return 0; }
