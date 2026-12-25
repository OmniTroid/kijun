// expect: exit 3
// [over.ics.list]/2: a designated-initializer-list converts only to an aggregate it can initialize,
// here A, which has a member x, and not B
struct A { int x, y; };
struct B { int y, z; };
int f(A a) { return a.x + 2; }
int f(B) { return 7; }
int main() { return f({.x = 1}); }
