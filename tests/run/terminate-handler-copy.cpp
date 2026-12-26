// expect: terminate
// [except.throw]/9: the exception handling mechanism invokes the copy constructor that initializes a
// handler's variable ([except.handle]/15); it exits via an exception: std::terminate, after the objects of
// the functions it called (it exits) and the try block's, and before any other handler.
extern "C" int putchar(int);
struct T { char c; ~T() { putchar(c); } };
void k() { T z{'z'}; throw 1; }
struct C { C() {} C(const C&) { T w{'w'}; k(); } };
int main() { T o{'o'}; try { T a{'a'}; throw C(); } catch (C c) { return 1; } catch (int) { return 2; } return 0; }
