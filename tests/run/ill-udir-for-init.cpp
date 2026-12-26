// expect: ill-formed
// [stmt.pre]/1: an init-statement is not a using-directive (before S35 an internal message)
namespace N { int x; }
int main() { for (using namespace N; ;) return 0; }
