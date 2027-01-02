// expect: not in the reference yet: line 5: a function declared through a typedef-name of a function type of another language linkage is not in the reference yet
// [dcl.link]/5's example (S93): `FUNC f2;` declares a function whose name has C++ language linkage and whose type has C
// language linkage, which a function's record (one language linkage for both) does not hold
extern "C" { typedef void FUNC(); }
FUNC f2;
int main() { return 0; }
