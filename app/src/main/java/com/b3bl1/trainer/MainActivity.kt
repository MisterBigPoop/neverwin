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

    private var libLoaded = false

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_main)

        val status = findViewById<TextView>(R.id.status)
        val btn = findViewById<Button>(R.id.btn_start)

        // lazy load inside onCreate, never in companion init
        try {
            System.loadLibrary("trainer")
            libLoaded = true
            status.text = "lib loaded"
            status.setTextColor(0xFF00FF00.toInt())
            Log.i("SF", "library loaded successfully")
        } catch (e: UnsatisfiedLinkError) {
            libLoaded = false
            status.text = "LIB ERROR:\n${e.message}"
            status.setTextColor(0xFFFF0000.toInt())
            btn.isEnabled = false
            Log.e("SF", "loadLibrary failed", e)
        } catch (e: Throwable) {
            libLoaded = false
            status.text = "UNKNOWN:\n${e.javaClass.simpleName}: ${e.message}"
            status.setTextColor(0xFFFF0000.toInt())
            btn.isEnabled = false
            Log.e("SF", "unexpected error during load", e)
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
                Log.i("SF", "service launched")
            } catch (e: Throwable) {
                status.text = "SERVICE FAIL:\n${e.message}"
                Log.e("SF", "startService crashed", e)
            }
        }
    }

    // NO companion object here — that was killing the app before UI appeared
}
