// expect: exit 5
// [basic.scope.scope]/4: a class after a function of its name in a namespace scope; the function hides it
// ([basic.lookup.general]/4)
int x() { return 3; }
struct x { int v; };
int main() { struct x t{2}; return x() + t.v; }
