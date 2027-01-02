// expect: exit 3
// [class.copy.ctor]/16, [class.copy.assign]/13 (S90): the implicit move of a union copies its object representation, as its
// copy does (MODEL.md 14's [I] on the implicit move constructor); `static_cast<U&&>(u)` stopped before S90
union U { int i; float f; };
int main() { U u; u.i = 3; U v = static_cast<U&&>(u); U w; w = static_cast<U&&>(v); return w.i; }
