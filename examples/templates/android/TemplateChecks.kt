package polyglue.example

import stamps.Point
import stamps.PointTemplate

internal object TemplateChecks {
    fun verify() {
        val point = Point(3, -4)
        check(PointTemplate.fieldCount == 2 && point.x + point.y == -1)
    }
}
