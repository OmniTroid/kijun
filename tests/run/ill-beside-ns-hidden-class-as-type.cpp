// expect: ill-formed
// [basic.lookup.general]/4: the variable declared after the class hides it, so `x` alone finds the
// variable and does not declare an object of the class
int x;
struct x { int v; };
int f() { x v; return 0; }
int main() { return 0; }
