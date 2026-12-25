// expect: ill-formed
// [over.assign]/1: an assignment operator is a non-static member function
struct S { int i; }; S& operator=(S& a, int); int main() { S a{1}; return a.i; }
