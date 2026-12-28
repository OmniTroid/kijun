// expect: not in the reference yet
// [dcl.enum]/5: an enumerator value calling a constexpr function
constexpr int f() { return 1; }
enum { a = f() };
int main() { return a - 1; }
