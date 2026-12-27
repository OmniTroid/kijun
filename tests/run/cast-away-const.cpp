// expect: exit 0
// [expr.cast]/4, [expr.const.cast]/3: a cast in C-style notation that casts away constness is a const_cast; reading
// the const object through its result is defined ([dcl.type.cv]/4 makes only a modification undefined). Before S40
// called ill-formed, S40 and S41 stopped on it
const int a = 2;
int main() { const int* p = &a; int* q = (int*)p; return *q - 2; }
