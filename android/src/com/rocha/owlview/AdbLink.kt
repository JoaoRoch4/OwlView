// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import java.io.Closeable
import java.io.DataInputStream
import java.io.EOFException
import java.io.IOException
import java.io.OutputStream
import java.math.BigInteger
import java.net.InetSocketAddress
import java.net.Socket
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.security.Principal
import java.security.PrivateKey
import java.security.cert.X509Certificate
import java.util.Base64
import javax.net.ssl.SSLContext
import javax.net.ssl.SSLEngine
import javax.net.ssl.SSLException
import javax.net.ssl.SSLSocket
import javax.net.ssl.X509ExtendedKeyManager
import javax.net.ssl.X509ExtendedTrustManager

// A connection to the phone's own adbd (Wireless debugging), as a computer's
// adb makes it (AOSP's docs/dev/protocol.md): the app pairs with it once
// (AdbPairing.kt), and then asks Android's shell what Shizuku used to be asked
// for (SystemReports.kt; the user, 2026-12-25: "Faz o app se conectar no ADB,
// porque o Shizuki não tá funcionando"). Only 127.0.0.1, never another device.
internal class AdbLink private constructor(private val socket: Socket) : Closeable {
    /** adbd doesn't know the app's key: never paired, or Android forgot it. */
    class NotPaired(cause: Throwable? = null) : IOException("the phone doesn't know this app's key: pair again", cause)

    private class Message(val command: Int, val first: Int, val second: Int, val data: ByteArray)

    private val from = DataInputStream(socket.getInputStream())
    private val to = socket.getOutputStream()

    /** Runs [command] in Android's shell and writes what it says, up to [most] bytes. */
    @Throws(IOException::class)
    fun run(command: String, out: OutputStream, most: Int) {
        send(to, OPEN, STREAM, 0, "exec:$command\u0000".toByteArray())
        var left = most
        while (true) {
            val message = receive(from)
            if (message.second != STREAM) continue // A stream that is already over.
            when (message.command) {
                WRITE -> {
                    out.write(message.data, 0, minOf(left, message.data.size))
                    left -= message.data.size
                    if (left <= 0) return
                    send(to, READY, STREAM, message.first)
                }
                CLOSE -> return
            }
        }
    }

    override fun close() = socket.close()

    companion object {
        const val CONNECT_MS = 3_000

        /** Longer than any of ShellReports' commands takes. */
        const val ANSWER_MS = 20_000

        private const val STREAM = 1
        private const val VERSION = 0x01000001
        private const val TLS_VERSION = 0x01000000
        private const val MOST_DATA = 256 * 1024

        private val CONNECT = word("CNXN")
        private val START_TLS = word("STLS")
        private val OPEN = word("OPEN")
        private val READY = word("OKAY")
        private val WRITE = word("WRTE")
        private val CLOSE = word("CLSE")

        private fun word(name: String) = ByteBuffer.wrap(name.toByteArray()).order(ByteOrder.LITTLE_ENDIAN).getInt()

        /** Connects to the adbd at [port]; NotPaired if it doesn't take the key. */
        @Throws(IOException::class)
        fun open(port: Int, tls: SSLContext): AdbLink {
            val plain = Socket()
            try {
                plain.connect(InetSocketAddress(BuildConfig.OWL_BRIDGE_HOST, port), CONNECT_MS)
                plain.soTimeout = ANSWER_MS
                plain.tcpNoDelay = true
                send(plain.getOutputStream(), CONNECT, VERSION, MOST_DATA, "host::features=cmd\u0000".toByteArray())
                if (receive(DataInputStream(plain.getInputStream())).command != START_TLS) {
                    throw IOException("port $port isn't Wireless debugging's")
                }
                send(plain.getOutputStream(), START_TLS, TLS_VERSION, 0)
                val secure = tls.socketFactory.createSocket(plain, "adb", port, true) as SSLSocket
                secure.useClientMode = true
                val link = try {
                    secure.startHandshake()
                    AdbLink(secure).also {
                        // TLS 1.3 says no to a key only now, at the first read.
                        if (receive(it.from).command != CONNECT) throw NotPaired()
                    }
                } catch (e: SSLException) {
                    throw NotPaired(e)
                } catch (e: EOFException) {
                    throw NotPaired(e)
                }
                return link
            } catch (e: Throwable) {
                plain.close()
                throw e
            }
        }

        private fun send(to: OutputStream, command: Int, first: Int, second: Int, data: ByteArray = ByteArray(0)) {
            val message = ByteBuffer.allocate(24 + data.size).order(ByteOrder.LITTLE_ENDIAN)
                .putInt(command).putInt(first).putInt(second).putInt(data.size)
                .putInt(data.sumOf { it.toInt() and 0xff }).putInt(command.inv())
                .put(data)
            to.write(message.array())
            to.flush()
        }

        private fun receive(from: DataInputStream): Message {
            val header = ByteBuffer.wrap(ByteArray(24).also(from::readFully)).order(ByteOrder.LITTLE_ENDIAN)
            val command = header.getInt()
            val first = header.getInt()
            val second = header.getInt()
            val size = header.getInt()
            header.getInt() // The sum: newer adbds leave it at 0.
            if (header.getInt() != command.inv() || size !in 0..MOST_DATA) throw IOException("this isn't adb's protocol")
            return Message(command, first, second, ByteArray(size).also(from::readFully))
        }

        /**
         * TLS as adb's: [key] says who the app is, and adbd's own certificate
         * says nothing, since it makes one up at each start. What proves adbd
         * is the pairing's code; whoever else listened on 127.0.0.1 would
         * learn the names of ShellReports' commands, and no more.
         */
        fun tls(key: PrivateKey, certificate: X509Certificate): SSLContext =
            SSLContext.getInstance("TLSv1.3").apply { init(arrayOf(OneKey(key, certificate)), arrayOf(AnyServer), null) }

        /**
         * An RSA-2048 public key as adb writes it in adb_keys: Android's own
         * layout (libcrypto_utils' android_pubkey) in base64, and a name.
         */
        fun publicKey(modulus: BigInteger, exponent: BigInteger, name: String): ByteArray {
            val words = 64
            val wrap = BigInteger.TWO.pow(32)
            val square = BigInteger.TWO.pow(2 * 32 * words).mod(modulus)
            val layout = ByteBuffer.allocate(4 * (3 + 2 * words)).order(ByteOrder.LITTLE_ENDIAN)
                .putInt(words)
                .putInt((wrap - modulus.modInverse(wrap)).toInt())
            for (number in arrayOf(modulus, square)) {
                for (word in 0 until words) layout.putInt((number shr (32 * word)).toInt())
            }
            layout.putInt(exponent.toInt())
            return Base64.getEncoder().encode(layout.array()) + " $name\u0000".toByteArray()
        }

        /** The words as one command of the shell's, each kept whole. */
        fun quoted(words: List<String>): String = words.joinToString(" ") { "'" + it.replace("'", "'\\''") + "'" }
    }

    // Always the same key: adbd names the ones it knows as if they were
    // authorities, and Java's own choice would find none of its own there.
    private class OneKey(private val key: PrivateKey, private val certificate: X509Certificate) :
        X509ExtendedKeyManager() {
        override fun getClientAliases(type: String?, issuers: Array<out Principal>?) = arrayOf(ALIAS)
        override fun chooseClientAlias(types: Array<out String>?, issuers: Array<out Principal>?, socket: Socket?) = ALIAS
        override fun getServerAliases(type: String?, issuers: Array<out Principal>?): Array<String>? = null
        override fun chooseServerAlias(type: String?, issuers: Array<out Principal>?, socket: Socket?): String? = null
        override fun getCertificateChain(alias: String?) = arrayOf(certificate)
        override fun getPrivateKey(alias: String?) = key

        private companion object {
            const val ALIAS = "adb"
        }
    }

    private object AnyServer : X509ExtendedTrustManager() {
        override fun checkClientTrusted(chain: Array<out X509Certificate>?, type: String?) = Unit
        override fun checkClientTrusted(chain: Array<out X509Certificate>?, type: String?, socket: Socket?) = Unit
        override fun checkClientTrusted(chain: Array<out X509Certificate>?, type: String?, engine: SSLEngine?) = Unit
        override fun checkServerTrusted(chain: Array<out X509Certificate>?, type: String?) = Unit
        override fun checkServerTrusted(chain: Array<out X509Certificate>?, type: String?, socket: Socket?) = Unit
        override fun checkServerTrusted(chain: Array<out X509Certificate>?, type: String?, engine: SSLEngine?) = Unit
        override fun getAcceptedIssuers() = emptyArray<X509Certificate>()
    }
}
