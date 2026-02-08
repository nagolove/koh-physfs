


return {


   {


      not_dependencies = {



         "lfs",



         "resvg",

      },



      artifact = "e",

      main = "main.c",

      src = "src",

      exclude_files = {},


      kind = 'app',

      debug_define = {
         ["BOX2C_SENSOR_SLEEP"] = "1",
      },

      release_define = {},



   },


}
