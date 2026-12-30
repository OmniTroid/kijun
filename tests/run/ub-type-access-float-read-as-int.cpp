// expect: undefined
// [basic.lval]/11 (S70; before, the float's encoding was read as the int's value): a float read through a glvalue of type int
int main() { float f = 1.0f; return *static_cast<int*>(static_cast<void*>(&f)) == 1065353216 ? 0 : 1; }
