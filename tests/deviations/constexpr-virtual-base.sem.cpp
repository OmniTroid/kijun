// expect: exit 5
// [class.default.ctor]/4: the implicitly-defined default constructor is constexpr, also for a class
// with a virtual base class (this draft has no exclusion for them), so `D d;` is constant-initialized
// ([expr.const.init], [basic.start.static]/2) and initialized before x's dynamic initialization reads
// d.k. Clang initializes d dynamically, after x (catalogue entry constexpr-virtual-base).
struct V { int v = 1; };
struct D : virtual V { int k = 5; };
D* get();
int x = get()->k;
D d;
D* get() { return &d; }
int main() { return x; }
