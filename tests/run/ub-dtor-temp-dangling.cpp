// expect: undefined: use of an object outside its lifetime [basic.life]
// [basic.life]/7: a pointer to a temporary used after the end of its full-expression
struct T { int v; ~T() {} const T* self() const { return this; } }; int main() { const T* p = T{1}.self(); return p->v; }
