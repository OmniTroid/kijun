// expect: undefined: use of an object outside its lifetime [basic.life]
// [basic.life]/7: a destructor that reads through a pointer to a destroyed object
struct T { int v; const T* other; ~T() { if (other) v = other->v; } }; int main() { T a{1, nullptr}; { T b{2, nullptr}; a.other = &b; } return 0; }
