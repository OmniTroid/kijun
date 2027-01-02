// expect: ill-formed
// [dcl.ref]/5: no pointers to references, also through a typedef-name ([dcl.ref]/7 collapses references only)
typedef int& L;
int main() { L* p = nullptr; return p != nullptr; }
