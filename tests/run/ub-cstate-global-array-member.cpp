// expect: undefined: a non-static member of an object referred to before its constructor begins [class.cdtor]/1
// [class.cdtor]/1's first example with an array: `&arr[0].y.i` in p's initializer, before the dynamic
// initialization of arr, refers to a member's member of an element whose constructor (non-trivial: Y's
// is user-provided) has not begun. Functions declared before arr and defined after it stand for the
// example's `extern`, which the subset lacks. Clang and GCC do not diagnose it at run time.
struct X { int i; };
struct Y : X { Y() {} };
struct B { int j; Y y; };
B* first();
int* p = &first()->y.i;
B arr[2];
B* first() { return &arr[0]; }
int main() { return p == &arr[0].y.i; }
