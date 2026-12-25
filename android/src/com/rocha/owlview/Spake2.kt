// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import java.math.BigInteger
import java.security.MessageDigest
import java.security.SecureRandom

// SPAKE2 over edwards25519, the client's side, byte for byte as BoringSSL's
// (crypto/curve25519/spake25519.cc), which adbd pairs with (AdbPairing.kt):
// two sides that know the same short code end with the same strong key, and
// whoever listens can't try codes against what they heard. Android has only
// SPAKE2+, another protocol.
//
// BigInteger takes a time that depends on the numbers: fine for a code used
// once, on the phone's own 127.0.0.1, and for nothing else.
internal class Spake2(
    password: ByteArray,
    private val myName: ByteArray,
    private val theirName: ByteArray,
    secret: ByteArray = ByteArray(64).also(SecureRandom()::nextBytes),
) {
    private val passwordHash = sha512(password)

    // The mask's scalar is made a multiple of 8 by adding the group's order:
    // BoringSSL's way of not leaking the hash's last three bits.
    private val passwordScalar = generateSequence(littleEndian(passwordHash).mod(ORDER)) { it + ORDER }
        .first { it.mod(EIGHT).signum() == 0 }

    // Times the cofactor, 8, which takes away any point of small order.
    private val privateScalar = littleEndian(secret).mod(ORDER) * EIGHT

    /** What the other side is sent, 32 bytes. */
    val message: ByteArray = (Point.BASE * privateScalar + Point.M * passwordScalar).encoded()

    /** The key, 64 bytes, from the other side's message; null if that is no point. */
    fun keyFrom(theirs: ByteArray): ByteArray? {
        val point = Point.decoded(theirs) ?: return null
        val shared = (point + -(Point.N * passwordScalar)) * privateScalar
        val sum = MessageDigest.getInstance("SHA-512")
        for (part in arrayOf(myName, theirName, message, theirs, shared.encoded(), passwordHash)) {
            sum.update(ByteArray(8) { (part.size.toLong() ushr (8 * it)).toByte() })
            sum.update(part)
        }
        return sum.digest()
    }

    // A point of edwards25519 in extended coordinates (x = X/Z, y = Y/Z,
    // xy = T/Z), whose one formula adds any two, a point to itself too.
    private class Point(val x: BigInteger, val y: BigInteger, val z: BigInteger, val t: BigInteger) {
        operator fun plus(other: Point): Point {
            val a = ((y - x) * (other.y - other.x)).mod(P)
            val b = ((y + x) * (other.y + other.x)).mod(P)
            val c = (t * other.t).mod(P) * TWO_D
            val d = z * other.z * BigInteger.TWO
            val e = b - a
            val f = (d - c).mod(P)
            val g = (d + c).mod(P)
            val h = b + a
            return Point((e * f).mod(P), (g * h).mod(P), (f * g).mod(P), (e * h).mod(P))
        }

        operator fun unaryMinus() = Point((-x).mod(P), y, z, (-t).mod(P))

        operator fun times(scalar: BigInteger): Point {
            var sum = Point(BigInteger.ZERO, BigInteger.ONE, BigInteger.ONE, BigInteger.ZERO)
            for (bit in scalar.bitLength() - 1 downTo 0) {
                sum += sum
                if (scalar.testBit(bit)) sum += this
            }
            return sum
        }

        // y, little endian, with x's last bit on top.
        fun encoded(): ByteArray {
            val over = z.modInverse(P)
            val bytes = littleEndian((y * over).mod(P), SIZE)
            if ((x * over).mod(P).testBit(0)) bytes[SIZE - 1] = (bytes[SIZE - 1].toInt() or 0x80).toByte()
            return bytes
        }

        companion object {
            private const val SIZE = 32
            private val D = (BigInteger.valueOf(-121665) * BigInteger.valueOf(121666).modInverse(P)).mod(P)
            private val TWO_D = (D + D).mod(P)
            private val ROOT_OF_MINUS_1 = BigInteger.TWO.modPow((P - BigInteger.ONE) / BigInteger.valueOf(4), P)

            // Their places in the class matter: decoded() needs what is above.
            val BASE = known("5866666666666666666666666666666666666666666666666666666666666666")

            /** What masks the client's message, and the server's. */
            val M = known("5ada7e4bf6ddd9adb6626d32131c6b5c51a1e347a3478f53cfcf441b88eed12e")
            val N = known("10e3df0ae37d8e7a99b5fe74b44672103dbddcbd06af680d71329a11693bc778")

            private fun known(hex: String) = decoded(hex.chunked(2).map { it.toInt(16).toByte() }.toByteArray())!!

            fun decoded(bytes: ByteArray): Point? {
                if (bytes.size != SIZE) return null
                val number = littleEndian(bytes)
                val y = number.clearBit(255).mod(P)
                val y2 = (y * y).mod(P)
                // x^2 = (y^2 - 1) / (d y^2 + 1)
                val x2 = ((y2 - BigInteger.ONE) * (D * y2 + BigInteger.ONE).modInverse(P)).mod(P)
                var x = x2.modPow((P + BigInteger.valueOf(3)) / EIGHT, P)
                if ((x * x - x2).mod(P).signum() != 0) x = (x * ROOT_OF_MINUS_1).mod(P)
                if ((x * x - x2).mod(P).signum() != 0) return null
                if (x.testBit(0) != number.testBit(255)) x = (-x).mod(P)
                return Point(x, y, BigInteger.ONE, (x * y).mod(P))
            }
        }
    }

    companion object {
        private val EIGHT = BigInteger.valueOf(8)
        private val P = BigInteger.TWO.pow(255) - BigInteger.valueOf(19)
        private val ORDER = BigInteger.TWO.pow(252) + BigInteger("27742317777372353535851937790883648493")

        private fun sha512(bytes: ByteArray) = MessageDigest.getInstance("SHA-512").digest(bytes)

        private fun littleEndian(bytes: ByteArray) = BigInteger(1, bytes.reversedArray())

        private fun littleEndian(number: BigInteger, size: Int) = ByteArray(size) { (number shr (8 * it)).toByte() }
    }
}
