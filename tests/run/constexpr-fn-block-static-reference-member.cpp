// expect: exit 4
// [expr.const.init]/1, /8, [class.temporary]/6: a constexpr block variable with static storage duration whose reference member
// binds a temporary of static storage duration; a later constant evaluation of the function reads the temporary (before S59
// the reference forgot the temporary's value after the body, Env.keepStatics, and stopped)
struct P { const int& m; };
constexpr int f() { static constexpr P p{4}; return p.m; }
static_assert(f() == 4);
int main() { return f(); }
