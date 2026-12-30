// expect: undefined
// [expr.new]/27 (S63): the storage deallocated when the constructor threw; a later delete of a copy of the pointer is not
// possible, so read the pointer's object through a pointer kept by the constructor
struct S;
S* seen = nullptr;
struct S { int v = 1; S() { seen = this; throw 1; } };
int main() { try { new S; } catch (int) {} return seen->v; }
