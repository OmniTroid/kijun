// expect: exit 5
// [dcl.type.elab]/2, [basic.scope.scope]/4: `struct x;`, then a variable of its name, then the class's
// definition, which the variable does not prevent
struct x;
int x = 3;
struct x { int v; };
int main() { struct x t{2}; return x + t.v; }
