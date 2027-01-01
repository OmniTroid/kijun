// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [basic.indet]/1, [class.base.init]/9, [dcl.constexpr]/4 (S83, S85; MODEL.md 9.1's and 9.2's S85 [D]s): the byte of an automatic
// constexpr object whose user-provided constexpr constructor default-initializes its member of an empty class: no
// zero-initialization, so the padding keeps the erroneous value of automatic storage, which the folded form leaves (no range
// changed it in the constant mode); `*p == 0` uses it. Before S85 a stop; before S83 the padding was taken for zero. Clang 21 and
// GCC 16 return 0 at -O0 and -O2 (an erroneous value the implementation chooses)
struct E { };
struct W { E e; constexpr W() {} };
int main() { constexpr W w; const unsigned char* p = static_cast<const unsigned char*>(static_cast<const void*>(&w)); return *p == 0 ? 0 : 1; }
