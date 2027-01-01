package polyglue.example

import kotlin.metadata.ClassKind
import kotlin.metadata.KmClass
import kotlin.metadata.KmClassifier
import kotlin.metadata.KmConstructor
import kotlin.metadata.KmFunction
import kotlin.metadata.KmProperty
import kotlin.metadata.KmType
import kotlin.metadata.KmTypeAlias
import kotlin.metadata.KmTypeProjection
import kotlin.metadata.KmValueParameter
import kotlin.metadata.MemberKind
import kotlin.metadata.Visibility
import kotlin.metadata.declaresDefaultValue
import kotlin.metadata.isData
import kotlin.metadata.isNullable
import kotlin.metadata.isSuspend
import kotlin.metadata.isVar
import kotlin.metadata.jvm.KotlinClassMetadata
import kotlin.metadata.kind
import kotlin.metadata.visibility

// Prints the public Kotlin API of each compiled class named in the arguments, one line per class or member, from the metadata the Kotlin compiler wrote. A class line starts at the margin and its members are indented.
object SignatureReader {
    @JvmStatic
    fun main(arguments: Array<String>) {
        arguments.forEach { name ->
            println(name)
            members(name).forEach { member -> println("    $member") }
        }
    }

    private fun members(name: String): List<String> {
        val metadata = Class.forName(name, false, javaClass.classLoader).getAnnotation(Metadata::class.java) ?: error("$name has no Kotlin metadata")

        return when (val content = KotlinClassMetadata.readStrict(metadata)) {
            is KotlinClassMetadata.Class -> classMembers(content.kmClass)
            is KotlinClassMetadata.FileFacade -> content.kmPackage.typeAliases.filter { it.visibility == Visibility.PUBLIC }.map(::typeAlias) + callables(content.kmPackage.functions, content.kmPackage.properties)
            else -> error("$name is neither a class nor a file")
        }
    }

    private fun classMembers(owner: KmClass): List<String> {
        val constructors = owner.constructors.filter { it.visibility == Visibility.PUBLIC }.map(::constructor)
        return listOf(declaration(owner)) + owner.kmEnumEntries.map { "enum entry ${it.name}" } + constructors + callables(owner.functions, owner.properties)
    }

    private fun declaration(owner: KmClass): String {
        val kind = when (owner.kind) {
            ClassKind.CLASS -> if (owner.isData) "data class" else "class"
            ClassKind.INTERFACE -> "interface"
            ClassKind.ENUM_CLASS -> "enum class"
            ClassKind.COMPANION_OBJECT -> "companion object"
            else -> error("${owner.name} is a ${owner.kind}, which the inventory does not describe")
        }

        return "$kind ${simpleName(owner.name)}"
    }

    // The members the compiler adds to a data class, such as copy, follow from its constructor.
    private fun callables(functions: List<KmFunction>, properties: List<KmProperty>): List<String> {
        val declared = functions.filter { it.visibility == Visibility.PUBLIC && it.kind == MemberKind.DECLARATION }
        return declared.map(::function) + properties.filter { it.visibility == Visibility.PUBLIC }.map(::property)
    }

    private fun constructor(member: KmConstructor): String = "constructor(${parameters(member.valueParameters)})"

    private fun function(member: KmFunction): String {
        val modifier = if (member.isSuspend) "suspend " else ""
        return "${modifier}fun ${receiver(member.receiverParameterType)}${member.name}(${parameters(member.valueParameters)}): ${type(member.returnType)}"
    }

    private fun property(member: KmProperty): String = "${if (member.isVar) "var" else "val"} ${receiver(member.receiverParameterType)}${member.name}: ${type(member.returnType)}"

    private fun typeAlias(alias: KmTypeAlias): String = "typealias ${alias.name} = ${type(alias.underlyingType)}"

    private fun receiver(receiver: KmType?): String = if (receiver == null) "" else "${type(receiver)}."

    private fun parameters(parameters: List<KmValueParameter>): String = parameters.joinToString { "${it.name}: ${type(it.type)}${if (it.declaresDefaultValue) " = ..." else ""}" }

    // A type written through an alias, such as a callback, shows the alias, because that is the name in the source and in the documentation.
    private fun type(type: KmType): String {
        val shown = type.abbreviatedType ?: type

        val name = when (val classifier = shown.classifier) {
            is KmClassifier.Class -> simpleName(classifier.name)
            is KmClassifier.TypeAlias -> simpleName(classifier.name)
            is KmClassifier.TypeParameter -> error("The inventory describes no type parameter")
        }

        val arguments = if (shown.arguments.isEmpty()) "" else shown.arguments.joinToString(prefix = "<", postfix = ">", transform = ::projection)
        return "$name$arguments${if (shown.isNullable) "?" else ""}"
    }

    private fun projection(projection: KmTypeProjection): String = projection.type?.let(::type) ?: "*"

    private fun simpleName(name: String): String = name.substringAfterLast('/')
}
