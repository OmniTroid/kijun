// expect: undefined
// [basic.lval]/11 (S70; before, the int was stored in the float's cell and read back as its encoding): a float modified through a
// glvalue of type int ([defns.access]: to modify is to access)
int main() { float f = 1.0f; *static_cast<int*>(static_cast<void*>(&f)) = 1073741824; return f == 2.0f ? 0 : 1; }
