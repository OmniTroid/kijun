// expect: undefined
// [basic.compound]/6, [basic.life]/1.4 (S68): an access to an implicitly created int after operator delete deallocated its
// storage: undefined whatever objects were created
int main() { int* q = static_cast<int*>(operator new(8)); q[0] = 1; operator delete(q); return q[0]; }
