// expect: exit 0
// [basic.start.term]/3, [expr.const.defns]/3, [class.dtor]/9: a defaulted destructor is a constexpr destructor, so an object
// of a polymorphic class whose destructor is defaulted, and one of a class whose member's is, has constant destruction
// although its destruction is not trivial; it is destroyed after every other object with static storage duration, so r's
// destructor, constructed first and so destroyed before the others by /4, reads the members of p and n and calls p's
// virtual function within their lifetimes (before S58 both tools called these reads undefined, /4's order; S55's [D] took
// such a destruction to have no effect), and the same holds for a constexpr variable (cp).
extern "C" int putchar(int);
struct P { virtual ~P() = default; int v = 5; virtual int f() const { return v; } };
struct M { P p; int w = 6; };
struct R { ~R(); };
R r;
P p;
M n;
constexpr P cp;
R::~R() { putchar('0' + p.v); putchar('0' + p.f()); putchar('0' + n.w); putchar('0' + n.p.f()); putchar('0' + cp.f()); }
int main() { return 0; }
