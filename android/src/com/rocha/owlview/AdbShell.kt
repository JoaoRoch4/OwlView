// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.Manifest
import android.content.Context
import android.content.SharedPreferences
import android.content.pm.PackageManager
import android.net.ssl.SSLSockets
import android.os.Build
import android.provider.Settings
import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import java.io.IOException
import java.net.ConnectException
import java.security.KeyPairGenerator
import java.security.KeyStore
import java.security.cert.X509Certificate
import java.security.interfaces.RSAPublicKey
import java.security.spec.RSAKeyGenParameterSpec
import javax.net.ssl.SSLContext
import javax.security.auth.x500.X500Principal

// The app's place among the phone's paired computers (Android's Wireless
// debugging): its key, whether adbd knows it, and a connection when one is
// needed. It only ever uses Wireless debugging that the user switched on; the
// app never switches it on or off.
internal object AdbShell {
    // In AndroidKeyStore: the key never leaves the phone's secure hardware, so
    // nobody can copy the app's files and be the app to adbd.
    private const val STORE = "AndroidKeyStore"
    private const val ALIAS = "adb"

    private const val PAIRED = "paired"
    private const val REFUSED = "refused"
    private const val PORT = "port"

    /** How long Android has to say where adbd is. */
    private const val FIND_MS = 5_000L

    /** Why the app can't connect now, in words; "" when it should. No waiting. */
    fun missing(context: Context): String = when {
        !paired(context) -> "the app isn't paired with the phone's ADB: Settings, Permissions, ADB"
        !switchedOn(context) -> "Wireless debugging is off: it is in Android's Developer options"
        else -> ""
    }

    /**
     * Whether only a new pairing helps: there was none, or adbd refused the key
     * the last time, as it does once Android forgets a computer that didn't
     * connect for some days.
     */
    fun needsCode(context: Context): Boolean = !paired(context) || kept(context).getBoolean(REFUSED, false)

    private fun paired(context: Context): Boolean = kept(context).getBoolean(PAIRED, false)

    /** Whether Wireless debugging is on, by what Android says; true when it won't say. */
    fun switchedOn(context: Context): Boolean =
        runCatching { Settings.Global.getInt(context.contentResolver, "adb_wifi_enabled", 0) == 1 }.getOrDefault(true)

    /** Whether Android lets the app look for the port. */
    fun mayFind(context: Context): Boolean = Build.VERSION.SDK_INT < Build.VERSION_CODES.CINNAMON_BUN ||
        context.checkSelfPermission(Manifest.permission.ACCESS_LOCAL_NETWORK) == PackageManager.PERMISSION_GRANTED

    /** Whether a connection really works, by making one. */
    fun works(context: Context): Boolean = missing(context).isEmpty() && try {
        connect(context) { false }.close()
        true
    } catch (_: Exception) {
        false
    }

    /**
     * A connection to the phone's adbd: at the port of the last one, or else
     * the one Android announces now. [over] ends the search.
     */
    @Throws(IOException::class)
    fun connect(context: Context, over: () -> Boolean): AdbLink {
        val tls = tls(entry())
        val last = kept(context).getInt(PORT, 0)
        var why: IOException? = null
        val attempt = { port: Int ->
            try {
                AdbLink.open(port, tls).also {
                    kept(context).edit().putInt(PORT, port).putBoolean(REFUSED, false).apply()
                }
            } catch (e: AdbLink.NotPaired) {
                kept(context).edit().putBoolean(REFUSED, true).apply()
                throw e
            } catch (e: IOException) {
                why = e // Not adbd's port, or no longer: the next one.
                null
            }
        }
        // An old port nobody listens at is refused at once.
        if (last != 0) attempt(last)?.let { return it }
        if (mayFind(context)) AdbPorts.first(context, AdbPorts.CONNECT, FIND_MS, over, attempt)?.let { return it }
        throw why ?: IOException(
            if (mayFind(context)) "Android announces no Wireless debugging" else "the app may not look at the local network"
        )
    }

    /** Nothing announces a pairing: its code isn't on the screen. */
    class NoPairing : IOException("no pairing code is on the screen")

    /** Pairs with the code Android shows, and makes sure adbd then answers. */
    @Throws(IOException::class)
    fun pair(context: Context, code: String) {
        val entry = entry()
        val key = entry.certificate.publicKey as RSAPublicKey
        // adbd's list shows what follows the space: one word.
        val mine = AdbLink.publicKey(key.modulus, key.publicExponent, context.packageName)
        AdbPorts.first(context, AdbPorts.PAIRING, FIND_MS, { false }) { port ->
            try {
                AdbPairing.pair(port, code, tls(entry), mine) {
                    SSLSockets.exportKeyingMaterial(it, AdbPairing.EXPORT_LABEL, null, AdbPairing.EXPORT_SIZE)
                        ?: throw IOException("this TLS connection exports no secret")
                }
            } catch (_: ConnectException) {
                null // An earlier code's, whose announcement is still around.
            }
        } ?: throw NoPairing()
        kept(context).edit().putBoolean(PAIRED, true).apply()
        connect(context) { false }.close()
    }

    private fun kept(context: Context): SharedPreferences = context.getSharedPreferences("adb", Context.MODE_PRIVATE)

    private fun tls(entry: KeyStore.PrivateKeyEntry): SSLContext =
        AdbLink.tls(entry.privateKey, entry.certificate as X509Certificate)

    // The key and its certificate, made the first time.
    @Synchronized
    private fun entry(): KeyStore.PrivateKeyEntry {
        val store = KeyStore.getInstance(STORE).apply { load(null) }
        if (!store.containsAlias(ALIAS)) {
            KeyPairGenerator.getInstance(KeyProperties.KEY_ALGORITHM_RSA, STORE).apply {
                initialize(
                    KeyGenParameterSpec.Builder(ALIAS, KeyProperties.PURPOSE_SIGN)
                        .setAlgorithmParameterSpec(RSAKeyGenParameterSpec(2048, RSAKeyGenParameterSpec.F4))
                        .setCertificateSubject(X500Principal("CN=OwlView"))
                        // TLS 1.3 signs with PSS, whose padding Android's TLS
                        // does by itself before it asks for the plain RSA.
                        .setDigests(KeyProperties.DIGEST_NONE, KeyProperties.DIGEST_SHA256)
                        .setSignaturePaddings(
                            KeyProperties.SIGNATURE_PADDING_RSA_PSS, KeyProperties.SIGNATURE_PADDING_RSA_PKCS1)
                        .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
                        .build()
                )
            }.generateKeyPair()
        }
        return store.getEntry(ALIAS, null) as KeyStore.PrivateKeyEntry
    }
}
