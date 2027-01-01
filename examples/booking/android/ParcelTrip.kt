package polyglue.example

import android.os.Bundle
import android.os.Parcel
import android.os.Parcelable

// Sends a value through the bytes of a Bundle, as Android does when it starts a screen or restores one.
object ParcelTrip {
    fun <T : Parcelable> travel(value: T, loader: ClassLoader): T {
        val sent = Bundle()
        sent.putParcelable("value", value)
        sent.putString("after", "end")

        val received = read(write(sent), loader)

        // A value that reads more or less than it wrote would shift everything after it.
        check(received.getString("after") == "end")

        @Suppress("DEPRECATION")
        return checkNotNull(received.getParcelable<T>("value"))
    }

    private fun write(bundle: Bundle): ByteArray {
        val parcel = Parcel.obtain()

        try {
            parcel.writeBundle(bundle)
            return parcel.marshall()
        } finally {
            parcel.recycle()
        }
    }

    private fun read(bytes: ByteArray, loader: ClassLoader): Bundle {
        val parcel = Parcel.obtain()

        try {
            parcel.unmarshall(bytes, 0, bytes.size)
            parcel.setDataPosition(0)
            val bundle = checkNotNull(parcel.readBundle(loader))

            // A Bundle reads its values on first use, so this reads them before the parcel is recycled.
            bundle.keySet()
            return bundle
        } finally {
            parcel.recycle()
        }
    }
}
