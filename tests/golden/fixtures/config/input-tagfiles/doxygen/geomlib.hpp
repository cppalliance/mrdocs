namespace geom {

using real = double;

enum class fill { solid, hollow };

enum color { red, green };

double pi();

class shape
{
public:
    virtual ~shape() = default;
    virtual double area() const = 0;
};

class circle : public shape
{
public:
    circle(double r);
    double area() const override;
    double radius;
};

template<int N>
struct box
{
    double volume() const;
};

} // namespace geom
