// expect: exit 2
// prints ut2u
// [basic.start.static]/2, [basic.start.term]/4: q is constant-initialized (T{2}, an aggregate), its temporary created at
// the program's start, but q is destroyed as if dynamically initialized: deemed constructed during x's initialization,
// between u0 and u1, and its temporary destroyed just after it ([class.temporary]/11)
extern "C" int putchar(int);
struct T { int v; ~T() { putchar('t'); putchar('0' + v); } };
struct U { ~U() { putchar('u'); } };
int f() { static const T& q = T{2}; return q.v; }
U u0;
int x = f();
U u1;
int main() { return x; }
