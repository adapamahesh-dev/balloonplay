package com.msd.baloonplay

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Rect
import android.graphics.Typeface
import android.view.WindowInsets
import android.view.WindowInsetsController
import com.google.androidgamesdk.GameActivity

class MainActivity : GameActivity() {
    companion object {
        init {
            System.loadLibrary("baloonplay")
        }
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) {
            hideSystemUi()
        }
    }

    // Called on the native rendering thread; it uses only local graphics objects.
    @Suppress("unused")
    fun createGlyphAtlas(): ByteArray {
        val cellWidth = 96
        val cellHeight = 144
        val columns = 16
        val width = cellWidth * columns
        val height = cellHeight * 6
        val bitmap = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888)
        try {
            val canvas = Canvas(bitmap)
            val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
                color = Color.WHITE
                typeface = Typeface.create("sans-serif", Typeface.BOLD)
                textSize = 128f
                isSubpixelText = true
            }
            val bounds = Rect()
            paint.getTextBounds("H", 0, 1, bounds)
            check(bounds.height() > 0)
            paint.textSize *= 96f / bounds.height()
            paint.getTextBounds("H", 0, 1, bounds)
            val baseline = 12f - bounds.top
            for (code in 33..126) {
                val glyph = code.toChar().toString()
                paint.textScaleX = 1f
                paint.getTextBounds(glyph, 0, 1, bounds)
                if (bounds.width() > 0) {
                    paint.textScaleX = minOf(1.15f, 68f / bounds.width())
                    paint.getTextBounds(glyph, 0, 1, bounds)
                }
                val index = code - 32
                val x = (index % columns) * cellWidth + 8f - bounds.left
                val y = (index / columns) * cellHeight + baseline
                canvas.drawText(glyph, x, y, paint)
            }
            val pixels = IntArray(width * height)
            bitmap.getPixels(pixels, 0, width, 0, 0, width, height)
            return ByteArray(pixels.size) { (pixels[it] ushr 24).toByte() }
        } finally {
            bitmap.recycle()
        }
    }

    private fun hideSystemUi() {
        window.insetsController?.apply {
            hide(WindowInsets.Type.systemBars())
            systemBarsBehavior = WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
        }
    }
}