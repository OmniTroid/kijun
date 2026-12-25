// expect: exit 12
// [basic.scope.pdecl]/5 (its example): the locus of an enumerator is after its definition, so
// `x = x` initializes the enumerator from the constant of namespace scope
const int x = 12;
int main() { enum { x = x }; return x; }
