// expect: exit 111
// [expr.const.core]/2, [lex.string]/9: string literal objects in constant evaluations: read through a pointer a
// constexpr function returns, a pointer compared with itself (one evaluation of the string-literal), comparisons that
// cannot depend on whether two evaluations give one object (the draft's b5 and b6), and a constexpr pointer variable
// initialized by a call (S53)
constexpr const char* lit() { return "foo"; }
constexpr bool self() { const char* p = lit(); return p == p; }
constexpr bool other() { return lit() == "bar"; }
constexpr bool b5() { return "foo" == "bar" + 0; }
constexpr bool b6() { return (const char*)"foo" == "oo"; }
constexpr char at(const char* p, int i) { return p[i]; }
static_assert(self() && !other() && !b5() && !b6());
static_assert(at(lit(), 1) == 'o');
constexpr const char* p = lit();
static_assert(at(p, 0) == 'f');
int main() { return at(p, 2); }
