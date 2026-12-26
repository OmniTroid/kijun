// expect: exit 4
// [except.ctor]/1, [except.throw]/9 note: a destructor invoked by stack unwinding that throws and handles
// an exception of its own does not exit via it, so the unwinding goes on.
extern "C" int putchar(int);
struct S { ~S() { try { throw 1; } catch (int) { putchar('c'); } putchar('~'); } };
int main() { try { S s; throw 4; } catch (int e) { putchar('!'); return e; } return 0; }
