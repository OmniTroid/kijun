// expect: exit 42
// [over.match.best], [expr.call]/2: overload resolution among virtual and non-virtual member functions
// selects one, and only a virtual one is called by the dynamic type
struct B { virtual int f(int) { return 1; } int f(long) { return 2; } virtual int f(char) { return 3; } };
struct D : B { int f(int) override { return 10; } int f(char) override { return 30; } };
int main() { D d; B& b = d; return b.f(1) + b.f(2L) + b.f((char)3); }
