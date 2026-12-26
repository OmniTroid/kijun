// expect: ill-formed
// [namespace.def.general]/1, the grammar: a nested-namespace-definition does not begin with inline; only
// an identifier after `::` may be preceded by it
inline namespace A::B { int x = 1; }
int main() { return 0; }
