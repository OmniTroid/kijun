// expect: ill-formed
// [dcl.init.list]/3.1: designators in declaration order
struct A { int x, y; }; int main() { A a = {.y = 1, .x = 2}; return a.x; }
