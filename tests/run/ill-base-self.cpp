// expect: ill-formed
// [class.derived.general]/2: a class is incomplete in its own base-clause
struct A : A { int a; }; int main() { return 0; }
