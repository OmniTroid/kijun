// expect: exit 6
// [class.static.data]/3: the initializer of the definition of a static data member is in the scope
// of its class, where the member x hides the namespace-scope x.
int x = 1;
struct S { static int x; static int y; };
int S::x = 5;
int S::y = x + 1;
int main() { return S::y; }
