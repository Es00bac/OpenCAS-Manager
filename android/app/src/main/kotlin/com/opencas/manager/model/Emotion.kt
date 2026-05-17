package com.opencas.manager.model

enum class Emotion(val assetName: String) {
    NEUTRAL("neutral.png"),
    ANNOYED("annoyed.png"),
    ANXIOUS("anxious.png"),
    APOLOGETIC("apologetic.png"),
    CARING("caring.png"),
    CONCERNED("concerned.png"),
    CONFIDENT("confident.png"),
    CONFUSED("confused.png"),
    CURIOUS("curious.png"),
    DETERMINED("determined.png"),
    EXCITED("excited.png"),
    FOCUSED("focused.png"),
    GRATEFUL("grateful.png"),
    HOPEFUL("hopeful.png"),
    JOY("joy.png"),
    MELANCHOLY("melancholy.png"),
    PLAYFUL("playful.png"),
    PROUD("proud.png"),
    SURPRISED("surprised.png"),
    THOUGHTFUL("thoughtful.png"),
    TIRED("tired.png")
}

object EmotionMapper {
    fun fromSomatic(somatic: String?): Emotion {
        return try {
            Emotion.valueOf(somatic?.uppercase() ?: "NEUTRAL")
        } catch (e: Exception) {
            Emotion.NEUTRAL
        }
    }
}
