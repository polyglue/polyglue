import Stamps

@main
struct StampsCheck {
    static func main() {
        let point = Point(x: 3, y: -4)
        precondition(Point.fieldCount == 2 && point.x + point.y == -1, "The custom Swift template output is wrong")
        print("Swift custom template passed")
    }
}
