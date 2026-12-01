package polyglue.example

import polyglue.example.greetings.Greeter
import polyglue.example.greetings.GreeterRelay
import polyglue.example.greetings.Greeting
import polyglue.example.greetings.GreetingListener
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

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

// The listener refuses every greeting, so its failure crosses into C++ and back to the Kotlin caller.
internal class KotlinRefusingListener : GreetingListener {
    override fun onGreeting(greeting: Greeting) {
        throw IllegalStateException("The listener refused")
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

            // A C++ failure reaches Kotlin with the operation and safe message it published.
            val empty = runCatching { greeter.greet("") }.exceptionOrNull() as? PolyGlueRuntimeError ?: error("An empty name must fail")
            check(empty.status == PolyGlueStatus.ProviderFailed && empty.details?.operation == "greetings.Greeter.greet" && empty.details?.message == "A greeting needs a name")

            // A Kotlin listener's failure crosses into C++ and comes back with the listener's operation and message.
            val refused = runCatching { greeter.announce(KotlinRefusingListener(), "Gil") }.exceptionOrNull() as? PolyGlueRuntimeError ?: error("A refusing listener must fail the call")
            check(refused.status == PolyGlueStatus.ProviderFailed && refused.details?.operation == "greetings.GreetingListener.onGreeting" && refused.details?.message == "The listener refused")
        }
    }
}
