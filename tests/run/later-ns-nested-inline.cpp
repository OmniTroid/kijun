// expect: not in the reference yet
// [namespace.def.general]/9: an inline namespace in a nested-namespace-definition, A::inline B
namespace A::inline B { int x = 6; }
int main() { return A::x; }
