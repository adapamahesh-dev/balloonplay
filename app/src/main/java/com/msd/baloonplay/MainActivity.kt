package com.msd.baloonplay

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Rect
import android.graphics.Typeface
import android.os.Bundle
import android.view.WindowInsets
import android.view.WindowInsetsController
import com.google.android.gms.ads.AdError
import com.google.android.gms.ads.AdRequest
import com.google.android.gms.ads.FullScreenContentCallback
import com.google.android.gms.ads.LoadAdError
import com.google.android.gms.ads.MobileAds
import com.google.android.gms.ads.rewarded.RewardedAd
import com.google.android.gms.ads.rewarded.RewardedAdLoadCallback
import com.google.androidgamesdk.GameActivity

class MainActivity : GameActivity() {
    companion object {
        // Google's sample rewarded ad unit. Replace with your own before release.
        private const val REWARDED_AD_UNIT_ID = "ca-app-pub-3940256099942544/5224354917"
        private const val AD_REWARDED = 1
        private const val AD_FAILED = 2

        init {
            System.loadLibrary("baloonplay")
        }
    }

    private var rewardedAd: RewardedAd? = null
    private var loadingAd = false
    private var showWhenLoaded = false

    private external fun nativeAdResult(result: Int)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        MobileAds.initialize(this) {}
        loadRewardedAd()
    }

    private fun loadRewardedAd() {
        if (loadingAd || rewardedAd != null) return
        loadingAd = true
        RewardedAd.load(this, REWARDED_AD_UNIT_ID, AdRequest.Builder().build(),
            object : RewardedAdLoadCallback() {
                override fun onAdLoaded(ad: RewardedAd) {
                    loadingAd = false
                    rewardedAd = ad
                    if (showWhenLoaded) {
                        showWhenLoaded = false
                        presentRewardedAd()
                    }
                }

                override fun onAdFailedToLoad(error: LoadAdError) {
                    loadingAd = false
                    if (showWhenLoaded) {
                        showWhenLoaded = false
                        nativeAdResult(AD_FAILED)
                    }
                }
            })
    }

    // Called from the native thread when the player taps the extra-life button.
    @Suppress("unused")
    fun showRewardedAd() {
        runOnUiThread {
            if (rewardedAd != null) {
                presentRewardedAd()
            } else {
                showWhenLoaded = true
                loadRewardedAd()
            }
        }
    }

    private fun presentRewardedAd() {
        val ad = rewardedAd ?: return
        rewardedAd = null
        var earned = false
        ad.fullScreenContentCallback = object : FullScreenContentCallback() {
            override fun onAdDismissedFullScreenContent() {
                nativeAdResult(if (earned) AD_REWARDED else AD_FAILED)
                loadRewardedAd()
            }

            override fun onAdFailedToShowFullScreenContent(error: AdError) {
                nativeAdResult(AD_FAILED)
                loadRewardedAd()
            }
        }
        ad.show(this) { earned = true }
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