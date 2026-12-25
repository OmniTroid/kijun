// expect: ill-formed
// [dcl.init.general]/20: an identifier in two designators
struct A { int x, y; }; int main() { A a = {.x = 1, .x = 2}; return a.x; }
