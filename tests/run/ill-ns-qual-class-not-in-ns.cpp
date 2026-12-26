// expect: ill-formed
// [class.pre]/3: struct N::C { ... }; with no class C declared in N
namespace N { }
struct N::C { int v; };
int main() { return 0; }
