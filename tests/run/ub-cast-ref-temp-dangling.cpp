// expect: undefined: use of an object outside its lifetime [basic.life]
// [class.temporary]/4, /6: the temporary of the static_cast is destroyed at the end of the full-expression; the pointer
// to it is used after its lifetime ended
int main() { const int* p = &static_cast<const int&>(1); return *p; }
