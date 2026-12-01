package polyglue.example

import java.time.Instant
import polyglue.example.schedule.Reminder

// The reminder answers with the second of the instant C++ hands it, so the check sees the instant crossed intact.
internal class KotlinReminder : Reminder {
    var heard: Instant? = null

    override fun remind(at: Instant): Int {
        heard = at
        return at.epochSecond.toInt()
    }
}
