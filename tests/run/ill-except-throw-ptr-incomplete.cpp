// expect: ill-formed
// [except.throw]/3: the exception object would be a pointer to an incomplete type other than cv void.
struct S; S* f();
int main() { throw f(); }
