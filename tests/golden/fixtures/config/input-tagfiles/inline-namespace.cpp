namespace inlinelib {

inline namespace v2 {

/** A class of ours, in the inline namespace the other set also documents.
*/
struct mine
{
};

} // namespace v2

/** A function of ours, inside the namespace the other set documents.

    Without the inline namespace, the other set's classes need no
    qualifying: @ref gadget, @ref gadget::run and @ref gadget::size, and
    its @ref detail::helper. Spelled with the inline namespace, the same
    class is @ref v2::gadget, and from the global namespace
    @ref inlinelib::v2::gadget. A class of ours is @ref mine, and
    @ref v2::mine too unless its members are moved.
*/
void
inside();

} // namespace inlinelib

/** A function of ours, in the global namespace.

    A class of another documentation set, named without the inline
    namespace its Doxygen tagfile puts it under: @ref inlinelib::gadget
    and its @ref inlinelib::gadget::run. Named with it, as in
    @ref inlinelib::v2::gadget, it links the same, and so does
    @ref inlinelib::detail::helper. A class of ours is
    @ref inlinelib::mine, and @ref inlinelib::v2::mine unless moved.
    @ref inlinelib::missing stays plain text.
*/
void
outside();
