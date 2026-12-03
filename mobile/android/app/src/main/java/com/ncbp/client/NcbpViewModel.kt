package com.ncbp.client

import android.app.Application
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import android.os.Build
import android.os.Handler
import android.os.Looper
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import java.security.MessageDigest

data class ClipEntry(
    val text: String,
    val source: String,
    val timestamp: Long = System.currentTimeMillis()
)

data class PeerState(
    val name: String,
    val sendTo: Boolean = true,
    val recvFrom: Boolean = true
)

class NcbpViewModel(application: Application) : AndroidViewModel(application) {

    companion object {
        var instance: NcbpViewModel? = null
    }

    private val bridge = NcbpBridge()
    private val mainHandler = Handler(Looper.getMainLooper())
    private val clipboardManager = application.getSystemService(Context.CLIPBOARD_SERVICE)
            as ClipboardManager

    @Volatile
    private var settingClipboard = false
    private var lastClipHash: ByteArray = ByteArray(32)

    val host = mutableStateOf("192.168.1.100")
    val port = mutableStateOf("31337")
    val passphrase = mutableStateOf("netclipboard")
    val deviceName = mutableStateOf("")
    val useTls = mutableStateOf(true)

    val isConnected = mutableStateOf(false)
    val mode = mutableStateOf(NcbpBridge.MODE_BOTH)
    val peers = mutableStateListOf<PeerState>()
    val clipHistory = mutableStateListOf<ClipEntry>()
    val logs = mutableStateListOf<String>()

    private val clipListener = ClipboardManager.OnPrimaryClipChangedListener {
        if (settingClipboard) return@OnPrimaryClipChangedListener
        if (!isConnected.value) return@OnPrimaryClipChangedListener
        if (mode.value == NcbpBridge.MODE_RECV) return@OnPrimaryClipChangedListener

        try {
            val clip = clipboardManager.primaryClip ?: return@OnPrimaryClipChangedListener
            if (clip.itemCount == 0) return@OnPrimaryClipChangedListener
            val text = clip.getItemAt(0).coerceToText(getApplication()).toString()
            if (text.isBlank()) return@OnPrimaryClipChangedListener

            val hash = sha256(text)
            if (hash.contentEquals(lastClipHash)) return@OnPrimaryClipChangedListener
            lastClipHash = hash

            viewModelScope.launch(Dispatchers.IO) {
                bridge.nativeSendClip(text)
                addLog("Sent: ${text.take(80)}")
            }
        } catch (_: Exception) {}
    }

    init {
        instance = this
        bridge.callback = object : NcbpBridge.Callback {
            override fun onClipReceived(text: String, source: String) {
                clipHistory.add(0, ClipEntry(text, source))
                addLog("Received from $source: ${text.take(80)}")
                setSystemClipboard(text)
            }

            override fun onPeerChanged(name: String, joined: Boolean) {
                addLog("$name ${if (joined) "joined" else "left"}")
            }
        }
    }

    private fun setSystemClipboard(text: String) {
        settingClipboard = true
        lastClipHash = sha256(text)
        mainHandler.post {
            try {
                clipboardManager.setPrimaryClip(
                    ClipData.newPlainText("ncbp", text)
                )
            } catch (_: Exception) {}
            mainHandler.postDelayed({ settingClipboard = false }, 500)
        }
    }

    private fun sha256(text: String): ByteArray {
        return MessageDigest.getInstance("SHA-256").digest(text.toByteArray())
    }

    private fun addLog(msg: String) {
        val ts = java.text.SimpleDateFormat("HH:mm:ss", java.util.Locale.getDefault())
            .format(java.util.Date())
        logs.add(0, "$ts  $msg")
        if (logs.size > 200) logs.removeRange(200, logs.size)
    }

    fun connect() {
        val name = deviceName.value.ifBlank { android.os.Build.MODEL }
        bridge.nativeInit(
            host.value,
            port.value.toIntOrNull() ?: 31337,
            passphrase.value,
            name,
            useTls.value
        )
        bridge.nativeSetMode(mode.value)

        if (bridge.nativeConnect()) {
            isConnected.value = true
            addLog("Connecting to ${host.value}:${port.value}")
            seedClipboardHash()
            startClipboardMonitor()
            startForegroundService()
            startPolling()
        } else {
            addLog("Connection failed")
        }
    }

    fun disconnect() {
        viewModelScope.launch(Dispatchers.IO) {
            bridge.nativeDisconnect()
            isConnected.value = false
            peers.clear()
            stopClipboardMonitor()
            stopForegroundService()
            addLog("Disconnected")
        }
    }

    fun sendClip(text: String) {
        if (text.isBlank()) return
        viewModelScope.launch(Dispatchers.IO) {
            bridge.nativeSendClip(text)
            addLog("Sent: ${text.take(80)}")
        }
    }

    fun setMode(m: Int) {
        mode.value = m
        bridge.nativeSetMode(m)
        val label = when (m) {
            NcbpBridge.MODE_SEND -> "send-only"
            NcbpBridge.MODE_RECV -> "receive-only"
            else -> "both"
        }
        addLog("Mode: $label")
    }

    fun toggleSendTo(index: Int) {
        if (index < 0 || index >= peers.size) return
        peers[index] = peers[index].copy(sendTo = !peers[index].sendTo)
        applyFilters()
    }

    fun toggleRecvFrom(index: Int) {
        if (index < 0 || index >= peers.size) return
        peers[index] = peers[index].copy(recvFrom = !peers[index].recvFrom)
        applyFilters()
    }

    private fun applyFilters() {
        val sendTargets = peers.filter { it.sendTo }.map { it.name }
        val recvTargets = peers.filter { it.recvFrom }.map { it.name }

        val sendArr = if (sendTargets.size == peers.size) null else sendTargets.toTypedArray()
        val recvArr = if (recvTargets.size == peers.size) null else recvTargets.toTypedArray()

        bridge.nativeSetSendTo(sendArr)
        bridge.nativeSetRecvFrom(recvArr)
    }

    private fun seedClipboardHash() {
        try {
            val clip = clipboardManager.primaryClip
            if (clip != null && clip.itemCount > 0) {
                val text = clip.getItemAt(0).coerceToText(getApplication()).toString()
                lastClipHash = sha256(text)
            }
        } catch (_: Exception) {}
    }

    private fun startClipboardMonitor() {
        mainHandler.post {
            clipboardManager.addPrimaryClipChangedListener(clipListener)
        }
    }

    private fun stopClipboardMonitor() {
        mainHandler.post {
            clipboardManager.removePrimaryClipChangedListener(clipListener)
        }
    }

    private fun startPolling() {
        viewModelScope.launch(Dispatchers.IO) {
            while (isConnected.value) {
                delay(2000)
                if (!bridge.nativeIsConnected()) {
                    isConnected.value = false
                    peers.clear()
                    stopClipboardMonitor()
                    stopForegroundService()
                    addLog("Connection lost")
                    break
                }
                val peerNames = bridge.nativeGetPeers()
                val existing = peers.map { it.name }.toSet()
                val newNames = peerNames.toSet()

                val toRemove = peers.filter { it.name !in newNames }
                peers.removeAll(toRemove)

                for (name in peerNames) {
                    if (name !in existing) {
                        peers.add(PeerState(name))
                    }
                }
            }
        }
    }

    private fun startForegroundService() {
        val ctx = getApplication<Application>()
        val intent = Intent(ctx, NcbpService::class.java).apply {
            putExtra("server", "${host.value}:${port.value}")
        }
        try {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                ctx.startForegroundService(intent)
            } else {
                ctx.startService(intent)
            }
        } catch (e: Exception) {
            addLog("Service start failed: ${e.message}")
        }
    }

    private fun stopForegroundService() {
        val ctx = getApplication<Application>()
        ctx.stopService(Intent(ctx, NcbpService::class.java))
    }

    override fun onCleared() {
        super.onCleared()
        instance = null
        stopClipboardMonitor()
        if (isConnected.value) {
            bridge.nativeDisconnect()
            stopForegroundService()
        }
    }
}
