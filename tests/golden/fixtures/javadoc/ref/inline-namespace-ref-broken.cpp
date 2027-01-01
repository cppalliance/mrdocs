namespace lib {
inline namespace v2 {

/** A widget
*/
struct widget {};

} // v2
} // lib

/** Only the inline namespace of lib is transparent

    See @ref lib::v3::widget, @ref lib::v2::v2::widget and @ref lib::widget
*/
void refs();
