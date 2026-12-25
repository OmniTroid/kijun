// expect: exit 1
// [over.ics.list]/8: a list converts to an aggregate that aggregate initialization can initialize
// from it; B has one member, so {1, 2} does not convert to it
struct A { int a, b; };
struct B { int a; };
int f(A) { return 1; }
int f(B) { return 2; }
int main() { return f({1, 2}); }
