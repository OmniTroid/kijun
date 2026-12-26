// expect: ill-formed
// [except.throw]/3: the exception object would have an incomplete type.
struct S; S& r();
int main() { throw r(); }
