// the constant evaluation: Clang 21.1.8 rejects ("static assertion expression is not an integral constant expression"),
// GCC 16.2.0 rejects ("non-constant condition for static assertion"); kijun accepts (MODEL.md 9.1 S72 [I]).
constexpr unsigned char h() { unsigned char c; return c; }
constexpr int f() { unsigned char d = h(); (void)d; return 1; }
static_assert(f() == 1);
int main() { return 0; }
