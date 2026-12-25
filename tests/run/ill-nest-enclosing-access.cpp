// expect: ill-formed
// [class.access.nest]/1 (example): the enclosing class has no special access to a nested class
class E { class I { int y; }; int g(I* p) { return p->y; } }; int main() { return 0; }
