// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.content.Context
import android.net.nsd.NsdManager
import android.net.nsd.NsdServiceInfo
import java.net.NetworkInterface
import java.util.concurrent.CopyOnWriteArrayList
import java.util.concurrent.Executor
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.TimeUnit

// Where the phone's own adbd listens: another port each time Wireless
// debugging is switched on, which Android announces on the local network
// (mDNS). Asking for it takes ACCESS_LOCAL_NETWORK since Android 17.
internal object AdbPorts {
    /** Wireless debugging, while it is on. */
    const val CONNECT = "_adb-tls-connect._tcp"

    /** "Pair device with pairing code", while its code is on the screen. */
    const val PAIRING = "_adb-tls-pairing._tcp"

    private const val STEP_MS = 200L
    private val here = Executor(Runnable::run)

    /**
     * Hands [use] each port this phone announces as [type], as they come, until
     * it returns something, which is returned; null after [ms], or as soon as
     * [over] says so. Never on the main thread.
     */
    fun <T : Any> first(context: Context, type: String, ms: Long, over: () -> Boolean, use: (Int) -> T?): T? {
        val nsd = context.getSystemService(NsdManager::class.java)
        val ports = LinkedBlockingQueue<Int>()
        val asked = CopyOnWriteArrayList<NsdManager.ServiceInfoCallback>()
        val discovery = object : NsdManager.DiscoveryListener {
            override fun onServiceFound(service: NsdServiceInfo) {
                val answer = object : NsdManager.ServiceInfoCallback {
                    override fun onServiceUpdated(service: NsdServiceInfo) {
                        if (service.port > 0 && isThisPhone(service)) ports.offer(service.port)
                    }

                    override fun onServiceLost() = Unit
                    override fun onServiceInfoCallbackRegistrationFailed(error: Int) {
                        asked.removeIf { it === this }
                    }

                    override fun onServiceInfoCallbackUnregistered() = Unit
                }
                asked += answer
                nsd.registerServiceInfoCallback(service, here, answer)
            }

            override fun onServiceLost(service: NsdServiceInfo) = Unit
            override fun onDiscoveryStarted(type: String) = Unit
            override fun onDiscoveryStopped(type: String) = Unit
            override fun onStartDiscoveryFailed(type: String, error: Int) = Unit
            override fun onStopDiscoveryFailed(type: String, error: Int) = Unit
        }
        nsd.discoverServices(type, NsdManager.PROTOCOL_DNS_SD, discovery)
        try {
            val tried = mutableSetOf<Int>()
            val end = System.nanoTime() + TimeUnit.MILLISECONDS.toNanos(ms)
            while (System.nanoTime() < end && !over()) {
                val port = ports.poll(STEP_MS, TimeUnit.MILLISECONDS) ?: continue
                if (tried.add(port)) use(port)?.let { return it }
            }
            return null
        } finally {
            // One that never started, or already ended, says so by throwing.
            runCatching { nsd.stopServiceDiscovery(discovery) }
            for (answer in asked) runCatching { nsd.unregisterServiceInfoCallback(answer) }
        }
    }

    // Another phone or a television on the same Wi-Fi may announce one too.
    private fun isThisPhone(service: NsdServiceInfo): Boolean =
        service.hostAddresses.any { runCatching { NetworkInterface.getByInetAddress(it) }.getOrNull() != null }
}
