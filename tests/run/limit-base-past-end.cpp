// expect: limit: a pointer past the end of an object converted to a pointer to a base class is not modelled
// [conv.ptr]/3 defines the result for a pointer to an object of the derived class; [I] one past the end is not modelled
struct B { int b; }; struct D : B { int d; }; int main() { D arr[2]{}; B* p = arr + 2; return p != nullptr; }
