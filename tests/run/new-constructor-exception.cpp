// expect: exit 0
// [expr.new]/27, [except.ctor]/3 (S63): the constructor throws: the member already constructed is destroyed, the deallocation
// function [expr.delete]/9 selects deallocates the storage, and the exception reaches the handler
extern "C" int putchar(int);
struct M { ~M() { putchar('m'); } };
struct S { M m; int t; S(int x) : t(x) { if (x) throw 1; } ~S() { putchar('s'); } };
int main() { try { S* p = new S(1); (void)p; } catch (int) { putchar('h'); } return 0; }
