// expect: exit 0
// [class.cdtor]/4: a virtual call from a constructor or destructor, directly, through a member
// function, and from the constructor and destructor of a member (through a pointer to the object),
// calls the final overrider in the class of the constructor or destructor: A while A is constructed
// and destroyed, B in between ([class.base.init]/15, [class.dtor]/13); [class.dtor]/11 a virtual
// destructor, overridden by B's ([class.virtual]/2)
extern "C" int putchar(int);
struct A;
struct M { A* o; M(A* o); ~M(); };
struct A { virtual void f() { putchar('a'); } void g() { f(); } M m; A() : m(this) { f(); g(); this->f(); } virtual ~A() { f(); g(); } };
struct B : A { void f() override { putchar('b'); } M n; B() : n(this) { f(); g(); } ~B() { f(); g(); } };
M::M(A* p) : o(p) { o->f(); }
M::~M() { o->f(); }
int main() { { B b; putchar('|'); b.f(); b.g(); putchar('|'); } putchar('\n'); return 0; }
