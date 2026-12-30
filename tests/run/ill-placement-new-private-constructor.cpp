// expect: ill-formed
// [expr.new]/24, [class.access.general]/7: the constructor the direct-initialization selects is private
#include <new>
class S { S(int, int) {} public: S(int) {} };
int main() { S s(1); new (&s) S(1, 2); return 0; }
