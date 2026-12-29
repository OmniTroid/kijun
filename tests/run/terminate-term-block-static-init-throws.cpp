// expect: terminate
// [stmt.dcl]/3, [basic.start.term]/4, [except.spec]/8, [except.handle]/7: the initialization of t, first passed during a's
// destruction, exits via an exception, which leaves a's destructor, whose exception specification is non-throwing
extern "C" int putchar(int);
int thr() { throw 1; }
struct T { int v; ~T() { putchar('t'); } };
struct A { ~A() { static T t{thr()}; putchar('a'); } };
struct C { char k; ~C() { putchar(k); } };
C c0{'0'}; A a; C c1{'1'};
int main() {}
