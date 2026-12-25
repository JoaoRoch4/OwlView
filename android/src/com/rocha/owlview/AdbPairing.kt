// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import java.io.DataInputStream
import java.io.DataOutputStream
import java.io.IOException
import java.net.InetSocketAddress
import java.net.Socket
import java.nio.ByteBuffer
import java.nio.ByteOrder
import javax.crypto.AEADBadTagException
import javax.crypto.Cipher
import javax.crypto.Mac
import javax.crypto.spec.GCMParameterSpec
import javax.crypto.spec.SecretKeySpec
import javax.net.ssl.SSLContext
import javax.net.ssl.SSLSocket

// Android's "Pair device with pairing code", the computer's side, done by the
// app to its own phone: adbd keeps the app's public key, and from then on
// answers it (AdbLink.kt). As AOSP's pairing_connection.cpp and pairing_auth.
//
// TLS first; the code and a secret only the two ends of that TLS know make
// SPAKE2's password; the key it gives encrypts the two public keys. A wrong
// code gives each side another key, and neither can read the other.
internal object AdbPairing {
    /** The code isn't the one on the phone's screen. */
    class WrongCode : IOException("the code isn't the one on the screen")

    private const val VERSION: Byte = 1
    private const val SPAKE2_MESSAGE: Byte = 0
    private const val PEER_INFO: Byte = 1

    // One size for every peer's, padded with zeros.
    private const val PEER_INFO_SIZE = 8192
    private const val RSA_PUBLIC_KEY: Byte = 0

    // C strings, whose last zero adbd counts too.
    const val EXPORT_LABEL = "adb-label\u0000"
    const val EXPORT_SIZE = 64
    private val CLIENT = "adb pair client\u0000".toByteArray()
    private val SERVER = "adb pair server\u0000".toByteArray()
    private val KEY_INFO = "adb pairing_auth aes-128-gcm key".toByteArray()

    /**
     * Pairs with the phone's adbd at [port], where it waits while the code is
     * on the screen. [secretOf] is the TLS connection's exported secret
     * (EXPORT_LABEL, EXPORT_SIZE), [publicKey] AdbKey's.
     */
    @Throws(IOException::class)
    fun pair(port: Int, code: String, tls: SSLContext, publicKey: ByteArray, secretOf: (SSLSocket) -> ByteArray) {
        val plain = Socket()
        plain.use {
            plain.connect(InetSocketAddress(BuildConfig.OWL_BRIDGE_HOST, port), AdbLink.CONNECT_MS)
            plain.soTimeout = AdbLink.ANSWER_MS
            val socket = tls.socketFactory.createSocket(plain, "adb", port, true) as SSLSocket
            socket.useClientMode = true
            socket.startHandshake()
            val from = DataInputStream(socket.inputStream)
            val to = DataOutputStream(socket.outputStream)

            val spake = Spake2(code.toByteArray() + secretOf(socket), CLIENT, SERVER)
            send(to, SPAKE2_MESSAGE, spake.message)
            val key = spake.keyFrom(receive(from, SPAKE2_MESSAGE))
                ?: throw IOException("adbd's answer is no point of the curve")

            val aes = SecretKeySpec(hkdf(key, KEY_INFO, 16), "AES")
            val mine = ByteBuffer.allocate(PEER_INFO_SIZE).put(RSA_PUBLIC_KEY).put(publicKey).array()
            // Each side counts its own packets, from 0: this is each one's first.
            send(to, PEER_INFO, cipher(Cipher.ENCRYPT_MODE, aes).doFinal(mine))
            // With another code adbd can't read ours and hangs up, or its own
            // can't be read here.
            try {
                cipher(Cipher.DECRYPT_MODE, aes).doFinal(receive(from, PEER_INFO))
            } catch (_: AEADBadTagException) {
                throw WrongCode()
            } catch (_: IOException) {
                throw WrongCode()
            }
        }
    }

    // version, type, then the payload's size and the payload.
    private fun send(to: DataOutputStream, type: Byte, payload: ByteArray) {
        to.write(ByteBuffer.allocate(6 + payload.size).put(VERSION).put(type).putInt(payload.size).put(payload).array())
        to.flush()
    }

    private fun receive(from: DataInputStream, type: Byte): ByteArray {
        val version = from.readByte()
        val got = from.readByte()
        val size = from.readInt()
        if (version != VERSION || got != type || size !in 1..2 * PEER_INFO_SIZE) {
            throw IOException("adbd's pairing speaks otherwise: version $version, type $got, $size bytes")
        }
        return ByteArray(size).also(from::readFully)
    }

    private fun cipher(mode: Int, key: SecretKeySpec): Cipher = Cipher.getInstance("AES/GCM/NoPadding").apply {
        val nonce = ByteBuffer.allocate(12).order(ByteOrder.LITTLE_ENDIAN).putLong(0).array()
        init(mode, key, GCMParameterSpec(128, nonce))
    }

    // RFC 5869 with SHA-256 and no salt, up to one block.
    private fun hkdf(secret: ByteArray, info: ByteArray, size: Int): ByteArray {
        val extracted = hmac(ByteArray(32), secret)
        return hmac(extracted, info + 1.toByte()).copyOf(size)
    }

    private fun hmac(key: ByteArray, text: ByteArray): ByteArray =
        Mac.getInstance("HmacSHA256").apply { init(SecretKeySpec(key, "HmacSHA256")) }.doFinal(text)
}
