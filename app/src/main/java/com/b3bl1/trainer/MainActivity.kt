package com.b3bl1.trainer

import android.content.Intent
import android.net.Uri
import android.os.Bundle
import android.provider.Settings
import android.util.Log
import android.widget.Button
import android.widget.TextView
import androidx.appcompat.app.AppCompatActivity

class MainActivity : AppCompatActivity() {

    private external fun nativeStatus(): String
    private var libLoaded = false

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_main)

        val status = findViewById<TextView>(R.id.status)
        val btn = findViewById<Button>(R.id.btn_start)

        try {
            System.loadLibrary("trainer")
            libLoaded = true
            val s = nativeStatus()
            status.text = "lib OK — $s"
            status.setTextColor(0xFF00FF00.toInt())
            Log.i("SF", "loaded: $s")
        } catch (e: Throwable) {
            libLoaded = false
            status.text = "LIB FAIL:\n${e.javaClass.simpleName}: ${e.message}"
            status.setTextColor(0xFFFF0000.toInt())
            btn.isEnabled = false
            Log.e("SF", "load failed", e)
        }

        btn.setOnClickListener {
            if (!libLoaded) return@setOnClickListener
            if (!Settings.canDrawOverlays(this)) {
                startActivity(Intent(Settings.ACTION_MANAGE_OVERLAY_PERMISSION,
                    Uri.parse("package:$packageName")))
                return@setOnClickListener
            }
            try {
                startService(Intent(this, OverlayService::class.java))
                status.text = "overlay started"
            } catch (e: Throwable) {
                status.text = "SERVICE FAIL: ${e.message}"
            }
        }
    }
}
