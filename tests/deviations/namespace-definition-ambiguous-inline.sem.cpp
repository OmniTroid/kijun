// expect: ill-formed
// [namespace.def.general]/2, [basic.lookup.general]/1: the identifier of the third namespace-definition
// is looked up in N and in N's inline namespace I, and finds two namespaces X, which are not one
// entity: ambiguous
namespace N {
  namespace X { }
  inline namespace I { namespace X { } }
  namespace X { }
}
int main() { return 0; }
