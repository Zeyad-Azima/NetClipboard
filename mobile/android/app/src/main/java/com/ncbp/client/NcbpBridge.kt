package com.ncbp.client

class NcbpBridge {

    interface Callback {
        fun onClipReceived(text: String, source: String)
        fun onPeerChanged(name: String, joined: Boolean)
    }

    var callback: Callback? = null

    fun onClipReceived(text: String, source: String) {
        callback?.onClipReceived(text, source)
    }

    fun onPeerChanged(name: String, joined: Boolean) {
        callback?.onPeerChanged(name, joined)
    }

    external fun nativeInit(
        host: String, port: Int, passphrase: String,
        deviceName: String, useTls: Boolean
    )

    external fun nativeConnect(): Boolean
    external fun nativeDisconnect()
    external fun nativeSendClip(text: String)
    external fun nativeGetPeers(): Array<String>
    external fun nativeSetMode(mode: Int)
    external fun nativeIsConnected(): Boolean
    external fun nativeSetSendTo(names: Array<String>?)
    external fun nativeSetRecvFrom(names: Array<String>?)

    companion object {
        const val MODE_BOTH = 0
        const val MODE_SEND = 1
        const val MODE_RECV = 2

        init {
            System.loadLibrary("ncbp_jni")
        }
    }
}
