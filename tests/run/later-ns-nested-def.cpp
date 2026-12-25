// expect: not in the reference yet
// [namespace.def]/2: a nested namespace definition
namespace A::B { int x = 7; }
int main() { return A::B::x; }
