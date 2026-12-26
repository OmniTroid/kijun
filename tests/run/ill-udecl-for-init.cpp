// expect: ill-formed
// [stmt.pre]/1: an init-statement is not a using-declaration (before S35 it was accepted)
namespace N { int x; }
int main() { for (using N::x; ;) return 0; }
