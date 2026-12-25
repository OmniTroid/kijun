// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [basic.scope.pdecl]/1 (its example): a variable is in scope in its own initializer, so the inner
// `x` is initialized from its own indeterminate value ([basic.indet]/2)
int main() { int x = 12; { int x = x; return x; } }
