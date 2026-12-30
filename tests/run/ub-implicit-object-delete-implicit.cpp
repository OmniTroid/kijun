// expect: undefined
// [expr.delete]/2 (S71; before, a stop): a delete-expression of the int implicit object creation created at the start of storage
// operator new returned: whatever objects it created, none is one a new-expression created
int main() { void* p = operator new(sizeof(int)); int* q = static_cast<int*>(p); *q = 1; delete q; return 0; }
