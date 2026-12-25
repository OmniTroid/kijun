// expect: ill-formed
// [basic.scope.scope]/6: a member function and a data member with one name
struct S { int f; void f(); }; int main() { return 0; }
