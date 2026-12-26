// expect: exit 5
// [basic.scope.scope]/4: a class after an enumerator of its name; the enumerator hides it
enum { x = 3 };
struct x { int v; };
int main() { struct x t{2}; return x + t.v; }
