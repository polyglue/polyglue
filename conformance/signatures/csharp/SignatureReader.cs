using System;
using System.Collections.Generic;
using System.Linq;
using System.Reflection;
using System.Runtime.CompilerServices;

namespace PolyGlueSignatures;

// Prints every public type of the namespace named in the argument with its public members, from the metadata of the built assembly. A type name starts at the margin and its members are indented.
public static class SignatureReader
{
    private const BindingFlags Declared = BindingFlags.Public | BindingFlags.Instance | BindingFlags.Static | BindingFlags.DeclaredOnly;

    private static readonly Dictionary<Type, string> Keywords = new() { [typeof(void)] = "void", [typeof(bool)] = "bool", [typeof(int)] = "int", [typeof(long)] = "long", [typeof(double)] = "double", [typeof(string)] = "string", [typeof(object)] = "object" };

    public static void Main(string[] arguments)
    {
        foreach (var type in typeof(SignatureReader).Assembly.GetExportedTypes().Where(type => type.Namespace == arguments[0]))
        {
            Console.WriteLine(type.Name);

            foreach (var member in Members(type))
            {
                Console.WriteLine($"    {member}");
            }
        }
    }

    private static IEnumerable<string> Members(Type type)
    {
        if (type.IsEnum)
        {
            return new[] { $"enum {type.Name} : {Name(type.GetEnumUnderlyingType())}" }.Concat(type.GetFields(BindingFlags.Public | BindingFlags.Static).Select(field => $"{field.Name} = {field.GetRawConstantValue()}"));
        }

        if (type.IsSubclassOf(typeof(Delegate)))
        {
            return new[] { $"delegate {Method(type.GetMethod("Invoke")!, type.Name)}" };
        }

        // The compiler marks the members it adds to a record, such as its equality.
        var constructors = type.GetConstructors(Declared).Select(constructor => $"{type.Name}({Parameters(constructor)})");
        var methods = type.GetMethods(Declared).Where(method => !method.IsSpecialName && !method.IsDefined(typeof(CompilerGeneratedAttribute))).Select(method => $"{(method.IsStatic ? "static " : "")}{Method(method, method.Name)}");
        var properties = type.GetProperties(Declared).Select(Property);
        var fields = type.GetFields(Declared).Select(field => $"{(field.IsStatic ? "static " : "")}{Name(field.FieldType, new NullabilityInfoContext().Create(field))} {field.Name}");
        return new[] { Declaration(type) }.Concat(constructors).Concat(methods).Concat(properties).Concat(fields);
    }

    private static string Declaration(Type type)
    {
        var isRecord = type.GetMethod("<Clone>$") != null;
        var kind = type.IsInterface ? "interface" : isRecord ? "record" : "class";
        var modifier = type.IsInterface ? "" : type.IsAbstract ? "abstract " : type.IsSealed ? "sealed " : "";
        var bases = type.GetInterfaces().Where(contract => contract.IsPublic && !contract.IsGenericType).Select(contract => contract.Name).Order(StringComparer.Ordinal).ToArray();
        return $"{modifier}{kind} {type.Name}{(bases.Length == 0 ? "" : $" : {string.Join(", ", bases)}")}";
    }

    private static string Method(MethodInfo method, string name) => $"{Name(method.ReturnType, new NullabilityInfoContext().Create(method.ReturnParameter))} {name}({Parameters(method)})";

    private static string Parameters(MethodBase method) => string.Join(", ", method.GetParameters().Select(parameter => $"{Name(parameter.ParameterType, new NullabilityInfoContext().Create(parameter))} {parameter.Name}{(parameter.HasDefaultValue ? " = default" : "")}"));

    private static string Property(PropertyInfo property)
    {
        // The compiler marks the setter that only an object initializer or a with expression calls.
        var isInit = property.SetMethod?.ReturnParameter.GetRequiredCustomModifiers().Contains(typeof(IsExternalInit)) == true;
        var setter = property.SetMethod is { IsPublic: true } ? isInit ? " init;" : " set;" : "";
        return $"{(property.GetMethod!.IsStatic ? "static " : "")}{Name(property.PropertyType, new NullabilityInfoContext().Create(property))} {property.Name} {{ get;{setter} }}";
    }

    private static string Name(Type type, NullabilityInfo? nullability = null)
    {
        if (Nullable.GetUnderlyingType(type) is { } value)
        {
            return $"{Name(value)}?";
        }

        var name = Keywords.TryGetValue(type, out var keyword) ? keyword : type.Name;

        if (type.IsGenericType)
        {
            var arguments = type.GetGenericArguments().Select((argument, index) => Name(argument, nullability?.GenericTypeArguments[index]));
            name = $"{type.Name[..type.Name.IndexOf('`')]}<{string.Join(", ", arguments)}>";
        }

        var isNullable = !type.IsValueType && nullability?.ReadState == NullabilityState.Nullable;
        return isNullable ? $"{name}?" : name;
    }
}
