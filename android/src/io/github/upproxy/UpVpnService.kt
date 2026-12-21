package io.github.upproxy

import android.content.Intent
import android.net.VpnService
import android.os.ParcelFileDescriptor

class UpVpnService : VpnService() {
    private var tunInterface: ParcelFileDescriptor? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        if (intent?.action == ACTION_STOP) {
            stopVpn()
            return START_NOT_STICKY
        }

        val builder = Builder()
            .setSession("UP")
            .addAddress("172.19.0.1", 30)
            .addRoute("0.0.0.0", 0)
            .setMtu(1400)
            .setBlocking(true)

        tunInterface = builder.establish()
        return START_STICKY
    }

    fun tunFd(): Int = tunInterface?.fd ?: -1

    private fun stopVpn() {
        tunInterface?.close()
        tunInterface = null
        stopSelf()
    }

    override fun onDestroy() {
        stopVpn()
        super.onDestroy()
    }

    companion object {
        const val ACTION_STOP = "io.github.upproxy.ACTION_STOP"
    }
}