// expect: exit 1
// [class.temporary]/6: the temporary a reference parameter binds lasts until the end of the full-expression containing
// the call, so the reference the function returns may be read there; [dcl.ref]/6
const int& self(const int& x) { return x; }
int main() { int v = self(1); return v; }
