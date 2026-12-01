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
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_main)

        val status = findViewById<TextView>(R.id.status)
        val btn = findViewById<Button>(R.id.btn_start)

        btn.setOnClickListener {
            if (!Settings.canDrawOverlays(this)) {
                startActivity(Intent(Settings.ACTION_MANAGE_OVERLAY_PERMISSION,
                    Uri.parse("package:$packageName")))
                return@setOnClickListener
            }
            try {
                startService(Intent(this, OverlayService::class.java))
                status.text = "overlay started"
                Log.i("SF", "service started")
            } catch (e: Throwable) {
                status.text = "FAIL: ${e.message}"
                Log.e("SF", "startService", e)
            }
        }
    }
}
