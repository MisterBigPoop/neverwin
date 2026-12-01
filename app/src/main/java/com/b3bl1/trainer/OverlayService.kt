package com.b3bl1.trainer

import android.app.*
import android.content.Context
import android.content.Intent
import android.graphics.PixelFormat
import android.os.IBinder
import android.util.Log
import android.view.*
import androidx.core.app.NotificationCompat

class OverlayService : Service() {
    private lateinit var wm: WindowManager
    private var menu: FloatingMenu? = null
    private var sv: SurfaceView? = null

    external fun nativeStart(s: Surface, w: Int, h: Int): Boolean
    external fun nativeStop()

    override fun onBind(i: Intent?): IBinder? = null

    override fun onCreate() {
        super.onCreate()
        
        // library already loaded by MainActivity — don't reload
        wm = getSystemService(Context.WINDOW_SERVICE) as WindowManager
        
        val ch = NotificationChannel("sf","Trainer",NotificationManager.IMPORTANCE_LOW)
        (getSystemService(NOTIFICATION_SERVICE) as NotificationManager).createNotificationChannel(ch)
        startForeground(1, NotificationCompat.Builder(this,"sf")
            .setContentTitle("StandFade").setSmallIcon(android.R.drawable.ic_menu_view).build())

        sv = SurfaceView(this).apply { 
            holder.setFormat(PixelFormat.TRANSLUCENT)
            setZOrderOnTop(true) 
        }
        
        val lp = WindowManager.LayoutParams(
            WindowManager.LayoutParams.MATCH_PARENT,
            WindowManager.LayoutParams.MATCH_PARENT,
            WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY,
            WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE or
            WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE or
            WindowManager.LayoutParams.FLAG_LAYOUT_NO_LIMITS,
            PixelFormat.TRANSLUCENT)
            
        try {
            wm.addView(sv!!, lp)
        } catch (e: Exception) {
            Log.e("SF", "failed to add surface view", e)
            stopSelf()
            return
        }

        sv!!.holder.addCallback(object : SurfaceHolder.Callback {
            override fun surfaceCreated(h: SurfaceHolder) {
                val d = resources.displayMetrics
                try {
                    val ok = nativeStart(h.surface, d.widthPixels, d.heightPixels)
                    Log.i("SF","nativeStart returned $ok")
                } catch (e: Throwable) { 
                    Log.e("SF","nativeStart exception",e)
                }
            }
            override fun surfaceChanged(h: SurfaceHolder, f: Int, w: Int, i: Int) {}
            override fun surfaceDestroyed(h: SurfaceHolder) {}
        })

        try {
            menu = FloatingMenu(this, wm).also { it.show() }
        } catch (e: Exception) {
            Log.e("SF", "menu creation failed", e)
        }
    }

    override fun onDestroy() {
        try { nativeStop() } catch (_: Exception) {}
        menu?.hide()
        sv?.let { try { wm.removeView(it) } catch (_: Exception) {} }
        super.onDestroy()
    }
    
    // no companion init — library handled elsewhere
}
