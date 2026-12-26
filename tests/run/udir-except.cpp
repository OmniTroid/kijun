// expect: exit 0
// [except.handle]/3: a handler for a base class found through a using-directive catches an exception
// object of a class derived from it, of an inline namespace
namespace Err {
  struct Base { int code; };
  inline namespace V1 { struct Bad : Base { }; }
}
using namespace Err;
int main() {
  try { throw Bad{{4}}; }
  catch (Base& b) { return b.code == 4 ? 0 : 1; }
  return 2;
}
