// expect: exit 0
// [except.handle]/15: a handler without a name copies the exception object into an object of its own,
// destroyed when the handler exits, before the exception object ([except.throw]/4).
extern "C" int putchar(int);
struct S { S() {} S(const S&) { putchar('c'); } ~S() { putchar('d'); } };
int main() { try { throw S(); } catch (S) { putchar('h'); } putchar('|'); try { throw S(); } catch (S&) { putchar('h'); } return 0; }
