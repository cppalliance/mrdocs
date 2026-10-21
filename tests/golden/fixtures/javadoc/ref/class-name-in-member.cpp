// Within a class, the name of the class names the class, not its
// constructors, as in C++. Only after a qualifier naming the class does a
// name refer to the constructors, when it is the name of the class or
// repeats the qualifier: `Widget::Widget`, `WidgetAlias::Widget` and
// `WidgetAlias::WidgetAlias`. So a reference to the class from one of its
// members links to the class, as the same reference from outside it does.
// A parameter list can only mean the constructors, so `Gadget(int)` refers
// to one of them from within the class too. And when a name refers to the
// constructors, no other member matches: `ToolAlias::ToolAlias` refers to
// the constructor of `Tool`, not to its nested class `ToolAlias`. The
// constructors that a class inherits follow the same rules, but one that
// it declares comes first.

/// A widget.
struct Widget
{
    /// Construct an empty widget.
    Widget();

    /// Resize it. See @ref Widget.
    void resize(int n);

    /// Reset it. See @ref Widget::Widget.
    void reset();
};

/// A gadget, with overloaded constructors.
struct Gadget
{
    /// Construct an empty gadget.
    Gadget();

    /// Construct a gadget of a given size.
    explicit Gadget(int n);

    /// @copydoc Gadget(int)
    explicit Gadget(long n);

    /// Grow it. See @ref Gadget(int).
    void grow(int n);

    /// Resize it. See @ref Gadget.
    void resize(int n);

    /// Reset it. See @ref Gadget::Gadget.
    void reset();
};

/// A gadget with only the constructors of @ref Gadget.
struct SmallGadget : Gadget
{
    /// The constructors of `Gadget`.
    using Gadget::Gadget;

    /// Shrink it. See @ref SmallGadget.
    void shrink();

    /// Empty it. See @ref SmallGadget::SmallGadget.
    void empty();

    /// Halve it. See @ref SmallGadget(int).
    void halve();
};

/// A gadget with a constructor of its own.
struct LargeGadget : Gadget
{
    /// The constructors of `Gadget`.
    using Gadget::Gadget;

    /// Construct a gadget with a name.
    explicit LargeGadget(char const* name);

    /// Fill it. See @ref LargeGadget::LargeGadget.
    void fill();
};

/// Use one. See @ref Widget.
void use(Widget& w);

/// Another name for @ref Widget.
using WidgetAlias = Widget;

/// Make one. See @ref WidgetAlias::Widget and @ref WidgetAlias::WidgetAlias.
Widget make();

struct Tool;

/// Another name for @ref Tool.
using ToolAlias = Tool;

/// A tool, with a nested class named like its alias.
struct Tool
{
    /// Not the constructor.
    struct ToolAlias {};

    /// Construct a tool.
    Tool();
};

/// Make one. See @ref ToolAlias::ToolAlias.
Tool makeTool();
