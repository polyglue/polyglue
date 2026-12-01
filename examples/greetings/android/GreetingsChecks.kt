package polyglue.example

import polyglue.example.greetings.Greeter
import polyglue.example.greetings.GreeterRelay
import polyglue.example.greetings.Greeting
import polyglue.example.greetings.GreetingListener

internal class KotlinGreetingListener : GreetingListener {
    var text: String = ""

    override fun onGreeting(greeting: Greeting) {
        text = greeting.text
    }
}

// The relay greets with the C++ greeter it receives and hands the same greeter back.
internal class KotlinGreeterRelay : GreeterRelay {
    override fun forward(greeter: Greeter, name: String): Greeter {
        greeter.greet(name)
        return greeter
    }
}

internal object GreetingsChecks {
    // Kotlin calls the C++ factory on the type itself and passes its own listener as an ordinary argument.
    fun verify() {
        Greeter.create("Hello").use { greeter ->
            check(greeter.greet("Ana").text == "Hello, Ana")

            val listener = KotlinGreetingListener()
            check(greeter.announce(listener, "Bia") == 2)
            check(listener.text == "Hello, Bia")

            val relayed = greeter.relay(KotlinGreeterRelay(), "Caio")
            check(relayed.text == "Relayed, Caio" && relayed.count == 2)
        }
    }
}
