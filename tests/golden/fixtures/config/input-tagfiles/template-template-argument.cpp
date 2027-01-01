namespace app {
/// App alloc
template<class T> struct alloc {};
/// App alloc picks the primary: @ref lib::is_spec<lib::alloc<int>, alloc>::yes
void app_alloc();
/// Library alloc picks the partial: @ref lib::is_spec<lib::alloc<int>, lib::alloc>::yes
void lib_alloc();
}
