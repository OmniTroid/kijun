// expect: exit 2
// [except.handle]/7: an exception thrown and caught inside a destructor does not leave its body, so
// std::terminate is not invoked.
// a destructor that throws and catches inside itself is fine
extern "C" int putchar(int);
struct S { ~S() { try { throw 1; } catch (int) { putchar('c'); } } };
int main() { try { S s; throw 2; } catch (int e) { return e; } return 0; }
