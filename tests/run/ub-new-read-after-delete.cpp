// expect: undefined
// [basic.compound]/6 (S63): an indirection through a pointer value not valid in the context of the evaluation, its
// storage deallocated
int main() { int* p = new int(3); delete p; return *p; }
