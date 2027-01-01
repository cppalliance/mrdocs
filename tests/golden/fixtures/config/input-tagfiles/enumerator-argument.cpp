namespace app {
/// Through the namespace: @ref tl::vt<tl::red, 1>
void through_namespace();
/// Through the enum: @ref tl::vt<tl::color::red, 1>
void through_enum();
/// Listed through the enum, written through the namespace: @ref tl::vt<tl::green, 1>
void listed_through_enum();
/// Listed through the enum, written through the enum: @ref tl::vt<tl::color::green, 1>
void listed_and_written_through_enum();
/// Scoped value: @ref tl::st<tl::shade::dark>
void scoped_value();
/// Other scoped value: @ref tl::st<tl::shade::light>
void other_scoped_value();
/// Class enum through the class: @ref tl::vw<tl::w::a>
void class_enum();
/// Class enum listed through the enum: @ref tl::vw<tl::w::b>
void class_enum_listed_through_enum();
/// Class enum written through the enum: @ref tl::vw<tl::w::e::b>
void class_enum_written_through_enum();
}
