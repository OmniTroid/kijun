// expect: undefined
// [except.ctor]/2, [class.cdtor]/1: unwinding destroys t, constructed after s, before s; s's destructor then
// refers to t's member after t's destructor finished: the checks of the construction states run during
// unwinding as at any other time.
extern "C" int putchar(int);
struct T { int v = 'a'; ~T() { } };
struct S { T* p = nullptr; ~S() { if (p) putchar(p->v); } };
int main() { try { S s; T t; s.p = &t; throw 1; } catch (int e) { return e; } return 0; }
