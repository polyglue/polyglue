package polyglue.support;

import java.lang.annotation.ElementType;
import java.lang.annotation.Retention;
import java.lang.annotation.RetentionPolicy;
import java.lang.annotation.Target;

/** Names the generated service binding of an interface, so ServiceRegistry can reach its slot from the interface class. */
@Retention(RetentionPolicy.RUNTIME)
@Target(ElementType.TYPE)
public @interface PolyGlueService {
    Class<? extends ServiceBinding<?>> value();
}
