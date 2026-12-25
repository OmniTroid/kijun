// expect: not in the reference yet
// [dcl.attr.grammar], [dcl.attr.fallthrough]: an attribute on a statement
int main() { int x = 1; switch (x) { case 1: x = 2; [[fallthrough]]; case 2: x += 1; } return x; }
