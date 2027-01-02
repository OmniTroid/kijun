// expect: ill-formed
// [except.handle]/1 (S90): an exception-declaration shall not denote an rvalue reference type, also through a typedef-name
typedef int&& R; int main() { try { throw 1; } catch (R e) { return e; } return 0; }
