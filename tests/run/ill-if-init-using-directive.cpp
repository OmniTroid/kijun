// expect: ill-formed
// [stmt.pre]/1: an init-statement is an expression-statement, a simple-declaration or an alias-declaration, not a
// using-directive
namespace N { int v = 1; }
int main() { if (using namespace N; v) return 1; return 0; }
